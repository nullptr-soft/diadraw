// The document window's file: its title, saving to disk or to a cloud, and exporting the view.

#include "window.hpp"

#include <winrt/Windows.ApplicationModel.DataTransfer.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

#include "diadraw/base/text.hpp"
#include "files.hpp"
#include "host/share.hpp"

namespace dd::winui {

winrt::fire_and_forget DocumentWindow::share_link()
{
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    using namespace winrt::Windows::ApplicationModel::DataTransfer;
    if (asking_) {
        co_return;
    }
    std::weak_ptr<char> alive = alive_;
    try {
        // Snapshot the live buffer even if the last keystroke has not been parsed yet.
        auto link = dd::host::share_link(box_text());
        if (!link) {
            flash(link.error().message, true);
            co_return;
        }
        asking_ = true;
        ContentDialog dialog;
        dialog.XamlRoot(root_.XamlRoot());
        dialog.Title(winrt::box_value(L"Share Link"));
        dialog.PrimaryButtonText(L"Copy Link");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Close);
        StackPanel body;
        body.Spacing(8);
        TextBlock detail;
        detail.TextWrapping(TextWrapping::Wrap);
        detail.Text(wide(std::string(dd::host::kShareDetail)));
        body.Children().Append(detail);
        TextBox address;
        address.Header(winrt::box_value(L"Diagram link"));
        address.IsReadOnly(true);
        auto url = wide(*link);
        address.Text(url);
        body.Children().Append(address);
        TextBlock error;
        error.TextWrapping(TextWrapping::Wrap);
        body.Children().Append(error);
        dialog.Content(body);
        dialog.PrimaryButtonClick(
            [address, error, url](auto const&, ContentDialogButtonClickEventArgs const& args) {
                try {
                    DataPackage data;
                    data.SetText(url);
                    Clipboard::SetContent(data);
                    Clipboard::Flush();
                } catch (const winrt::hresult_error&) {
                    args.Cancel(true);
                    error.Text(L"Could not copy the link. Copy the selected text with Ctrl+C.");
                    address.Focus(FocusState::Programmatic);
                    address.SelectAll();
                }
            });
        auto result = co_await dialog.ShowAsync();
        if (!alive.expired() && result == ContentDialogResult::Primary) {
            flash("Link copied");
        }
    } catch (const winrt::hresult_error&) {
        if (!alive.expired()) {
            flash("Could not open Share Link", true);
        }
    }
    if (!alive.expired()) {
        asking_ = false;
    }
}

void DocumentWindow::update_title()
{
    std::string name = cloud_
        ? cloud_->name + " (" + std::string(dd::host::cloud::label(cloud_->provider)) + ")"
        : path_.empty() ? "Untitled"
                        : path_.substr(path_.find_last_of("/\\") + 1);
    window_.Title(wide((committed_ != saved_ ? "• " : "") + name + " — DiaDraw"));
}

void DocumentWindow::write_to(const std::string& path)
{
    sync_from_text();
    std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
    out << committed_;
    if (!out) {
        return flash("Could not save " + path, true);
    }
    path_ = path;
    cloud_.reset();
    saved_ = committed_;
    update_title();
}

void DocumentWindow::save()
{
    if (cloud_) {
        namespace cloud = dd::host::cloud;
        sync_from_text();
        std::weak_ptr<char> alive = alive_;
        flash("Saving to " + std::string(cloud::label(cloud_->provider)) + "…");
        cloud_saver_.save(post_to(window_.DispatcherQueue()), *cloud_, committed_,
            [this, alive](const cloud::SaveOutcome& outcome) {
                if (alive.expired()) {
                    return;
                }
                // The sign-in ran out: sign in from the cloud window, then save again.
                if (outcome.needs_sign_in) {
                    return show_cloud(outcome.place.provider, outcome.message);
                }
                if (!outcome.ok) {
                    return flash(outcome.message, true);
                }
                // Typing meanwhile, or a move to another place, keeps the document modified.
                if (cloud_ && cloud_->provider == outcome.place.provider
                    && cloud_->id == outcome.place.id) {
                    saved_ = outcome.text;
                }
                update_title();
                flash(outcome.message);
            });
        return;
    }
    if (path_.empty()) {
        return save_as();
    }
    write_to(path_);
}

void DocumentWindow::set_cloud(const dd::host::cloud::Place& place, const std::string& text)
{
    sync_from_text();
    cloud_ = place;
    last_provider_ = place.provider;
    path_.clear();
    saved_ = text;
    update_title();
}

void DocumentWindow::show_cloud(
    std::optional<dd::host::cloud::Provider> provider, const std::string& message)
{
    namespace cloud = dd::host::cloud;
    if (!cloud_window_) {
        CloudWindow::Callbacks callbacks;
        callbacks.text = [this] {
            sync_from_text();
            return committed_;
        };
        callbacks.suggested_name = [this] {
            return cloud_       ? cloud::plain_name(cloud_->name)
                : path_.empty() ? std::string("Untitled")
                                : cloud::plain_name(path_.substr(path_.find_last_of("/\\") + 1));
        };
        callbacks.editing = [this] { return cloud_; };
        callbacks.saved = [this](const dd::host::cloud::Place& place, const std::string& text) {
            set_cloud(place, text);
            flash("Saved " + place.name + " in " + std::string(cloud::label(place.provider)));
        };
        callbacks.opened = [this](const dd::host::cloud::Place& place, const std::string& text) {
            last_provider_ = place.provider;
            // An untouched new window takes the diagram; otherwise it opens in a window of its own,
            // as Open does.
            sync_from_text();
            if (path_.empty() && !cloud_ && committed_ == saved_) {
                load(normalize_line_breaks(text));
                set_cloud(place, committed_);
            } else if (actions_.open_text) {
                if (auto* window = actions_.open_text(text)) {
                    window->set_cloud(place, window->committed_);
                }
            }
        };
        callbacks.renamed = [this](const dd::host::cloud::Place& place) {
            if (cloud_ && cloud_->provider == place.provider && cloud_->id == place.id) {
                cloud_->name = place.name;
                update_title();
            }
        };
        callbacks.removed = [this](const dd::host::cloud::Place& place) {
            if (cloud_ && cloud_->provider == place.provider && cloud_->id == place.id) {
                // The text stays, unsaved: saving again asks where.
                cloud_.reset();
                saved_.clear();
                update_title();
            }
        };
        cloud_window_ = std::make_unique<CloudWindow>(std::move(callbacks));
    }
    const auto chosen = provider ? *provider : cloud_ ? cloud_->provider : last_provider_;
    last_provider_ = chosen;
    cloud_window_->show(chosen, message);
}

void DocumentWindow::save_as()
{
    std::string name
        = path_.empty() ? "untitled.draw" : path_.substr(path_.find_last_of("/\\") + 1);
    if (auto path = choose_save(handle_of(window_), name)) {
        write_to(*path);
    }
}

void DocumentWindow::export_as(const std::string& extension)
{
    sync_from_text();
    Result<std::string> data = extension == "svg" ? doc_->svg()
        : extension == "png"                      ? doc_->png()
        : extension == "pdf"                      ? doc_->pdf()
        : extension == "drawio"                   ? Result<std::string>(doc_->drawio())
                                                  : Result<std::string>(doc_->bpmn());
    if (!data) {
        return flash(data.error().message, true);
    }
    std::string base = path_.empty() ? "untitled" : path_.substr(path_.find_last_of("/\\") + 1);
    if (auto dot = base.rfind('.'); dot != std::string::npos) {
        base.resize(dot);
    }
    auto path = choose_save(handle_of(window_), base + "." + extension);
    if (!path) {
        return;
    }
    std::ofstream out(std::filesystem::u8path(*path), std::ios::binary);
    out << *data;
    if (!out) {
        flash("Could not write " + *path, true);
    }
}

} // namespace dd::winui
