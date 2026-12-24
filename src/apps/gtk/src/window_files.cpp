// The document window's file: its title, saving to disk or to a cloud, and exporting the view.

#include "window.hpp"

#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "host/share.hpp"

namespace dd::gtk {

void DocumentWindow::update_title()
{
    std::string name = cloud_
        ? cloud_->name + " (" + std::string(dd::host::cloud::label(cloud_->provider)) + ")"
        : path_.empty() ? "Untitled"
                        : Glib::path_get_basename(path_);
    set_title((buffer_->get_modified() ? "• " : "") + name + " — DiaDraw");
}

void DocumentWindow::write_to(const std::string& path)
{
    std::ofstream out(path, std::ios::binary);
    out << buffer_->get_text(true);
    if (!out) {
        return flash("Could not save " + path, true);
    }
    path_ = path;
    cloud_.reset();
    buffer_->set_modified(false);
    update_title();
}

void DocumentWindow::save()
{
    if (cloud_) {
        namespace cloud = dd::host::cloud;
        std::weak_ptr<bool> alive = alive_;
        // Keep the app running until the save is done, even if the last window closes meanwhile.
        Glib::RefPtr<Gio::Application> app = Gio::Application::get_default();
        if (app) {
            app->hold();
        }
        flash("Saving to " + std::string(cloud::label(cloud_->provider)) + "…");
        cloud_saver_.save(post_to_main, *cloud_, buffer_->get_text(true),
            [this, alive, app](const cloud::SaveOutcome& outcome) {
                if (app) {
                    app->release();
                }
                if (alive.expired()) {
                    return;
                }
                // The sign-in ran out: sign in from the dialog, then save again.
                if (outcome.needs_sign_in) {
                    return show_cloud(outcome.place.provider, outcome.message);
                }
                if (!outcome.ok) {
                    return flash(outcome.message, true);
                }
                // Typing meanwhile, or a move to another place, keeps the document modified.
                if (cloud_ && cloud_->provider == outcome.place.provider
                    && cloud_->id == outcome.place.id
                    && std::string(buffer_->get_text(true)) == outcome.text) {
                    buffer_->set_modified(false);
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
    cloud_ = place;
    last_provider_ = place.provider;
    path_.clear();
    if (std::string(buffer_->get_text(true)) == text) {
        buffer_->set_modified(false);
    }
    update_title();
}

void DocumentWindow::show_cloud(
    std::optional<dd::host::cloud::Provider> provider, const std::string& message)
{
    namespace cloud = dd::host::cloud;
    if (!cloud_dialog_) {
        CloudDialog::Callbacks callbacks;
        callbacks.text = [this] { return std::string(buffer_->get_text(true)); };
        callbacks.suggested_name = [this] {
            return cloud_       ? cloud::plain_name(cloud_->name)
                : path_.empty() ? std::string("Untitled")
                                : cloud::plain_name(Glib::path_get_basename(path_));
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
            DocumentWindow* target = this;
            if (!path_.empty() || cloud_ || buffer_->get_modified()) {
                target = open_window ? open_window("", text) : nullptr;
            } else {
                load(text);
            }
            if (target) {
                target->set_cloud(place, text);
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
                buffer_->set_modified(true);
                update_title();
            }
        };
        cloud_dialog_ = std::make_unique<CloudDialog>(*this, std::move(callbacks));
    }
    const auto chosen = provider ? *provider : cloud_ ? cloud_->provider : last_provider_;
    last_provider_ = chosen;
    cloud_dialog_->show_for(chosen, message);
}

void DocumentWindow::save_as()
{
    auto dialog = Gtk::FileDialog::create();
    dialog->set_initial_name(path_.empty() ? "untitled.draw" : Glib::path_get_basename(path_));
    dialog->save(*this, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
        try {
            if (auto file = dialog->save_finish(result)) {
                write_to(file->get_path());
            }
        } catch (const Glib::Error&) {
            // cancelled
        }
    });
}

void DocumentWindow::share_link()
{
    // The source buffer includes folded text and edits still waiting for the parse timer.
    auto link = dd::host::share_link(buffer_->get_text(true).raw());
    if (!link) {
        return flash(link.error().message, true);
    }
    auto alert = Gtk::AlertDialog::create("Share Link");
    alert->set_detail(std::string(dd::host::kShareDetail));
    alert->set_buttons({ "Cancel", "Copy Link" });
    alert->set_cancel_button(0);
    alert->set_default_button(1);
    std::weak_ptr<bool> alive = alive_;
    alert->choose(*this,
        [this, alive, alert, url = std::move(*link)](const Glib::RefPtr<Gio::AsyncResult>& answer) {
            try {
                if (alert->choose_finish(answer) == 1 && !alive.expired()) {
                    get_clipboard()->set_text(url);
                    flash("Link copied");
                }
            } catch (const Glib::Error&) {
                // Dismissed.
            }
        });
}

void DocumentWindow::export_as(const std::string& extension)
{
    Result<std::string> data = extension == "svg" ? doc_->svg()
        : extension == "png"                      ? doc_->png()
        : extension == "pdf"                      ? doc_->pdf()
        : extension == "drawio"                   ? Result<std::string>(doc_->drawio())
                                                  : Result<std::string>(doc_->bpmn());
    if (!data) {
        return flash(data.error().message, true);
    }
    std::string base = path_.empty() ? "untitled" : Glib::path_get_basename(path_);
    if (auto dot = base.rfind('.'); dot != std::string::npos) {
        base.resize(dot);
    }
    auto dialog = Gtk::FileDialog::create();
    dialog->set_initial_name(base + "." + extension);
    auto bytes = std::make_shared<std::string>(std::move(*data));
    dialog->save(*this, [this, dialog, bytes](const Glib::RefPtr<Gio::AsyncResult>& result) {
        try {
            if (auto file = dialog->save_finish(result)) {
                std::ofstream out(file->get_path(), std::ios::binary);
                out << *bytes;
                if (!out) {
                    flash("Could not write " + file->get_path(), true);
                }
            }
        } catch (const Glib::Error&) {
            // cancelled
        }
    });
}

} // namespace dd::gtk
