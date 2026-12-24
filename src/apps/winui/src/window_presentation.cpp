// A separate visual tree takes the editor and its keyboard accelerators out of the presentation.
#include "window.hpp"

#include <memory>
#include <utility>

#include "host/presentation.hpp"
#include "painter.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Microsoft::UI::Windowing::AppWindowPresenterKind;
using winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs;
using winrt::Windows::System::VirtualKey;

struct DocumentWindow::Slides {
    explicit Slides(const host::Document& document)
        : show(document)
    {
    }

    host::Presentation show;
    winrt::Microsoft::Graphics::Canvas::UI::Xaml::CanvasControl surface;
    TextBlock name;
    winrt::Microsoft::UI::Windowing::AppWindowPresenter previous { nullptr };
};

void DocumentWindow::present_diagram()
{
    if (slides_ || asking_) {
        return;
    }
    sync_from_text();
    if (doc_->views().empty()) {
        return flash("There is no view to present", true);
    }
    auto slides = std::make_shared<Slides>(*doc_);
    std::weak_ptr<Slides> weak = slides;
    Grid stage;
    stage.RequestedTheme(ElementTheme::Light);
    stage.Background(root_.Background());
    RowDefinition page, controls;
    page.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    controls.Height(GridLengthHelper::Auto());
    stage.RowDefinitions().Append(page);
    stage.RowDefinitions().Append(controls);
    slides->surface.ClearColor(winrt::Windows::UI::Color { 255, 248, 250, 252 });
    slides->surface.Draw(
        [this, weak](auto const&,
            winrt::Microsoft::Graphics::Canvas::UI::Xaml::CanvasDrawEventArgs const& args) {
            auto active = weak.lock();
            if (!active) {
                return;
            }
            const auto& drawing = active->show.page(canvas_.canvas());
            if (!drawing) {
                return;
            }
            if (auto fit = host::fit_page(drawing->width, drawing->height,
                    active->surface.ActualWidth(), active->surface.ActualHeight())) {
                auto ds = args.DrawingSession();
                const auto scale = static_cast<float>(fit->scale);
                ds.Transform(winrt::Windows::Foundation::Numerics::float3x2(
                    scale, 0, 0, scale, static_cast<float>(fit->x), static_cast<float>(fit->y)));
                paint(ds, *drawing);
            }
        });
    stage.Children().Append(slides->surface);

    StackPanel bar;
    bar.Orientation(Orientation::Horizontal);
    bar.HorizontalAlignment(HorizontalAlignment::Center);
    bar.Margin(ThicknessHelper::FromUniformLength(10));
    bar.Spacing(12);
    Button previous, next, exit;
    previous.Content(winrt::box_value(L"Previous"));
    next.Content(winrt::box_value(L"Next"));
    exit.Content(winrt::box_value(L"Exit"));
    previous.IsEnabled(doc_->views().size() > 1);
    next.IsEnabled(doc_->views().size() > 1);
    slides->name.VerticalAlignment(VerticalAlignment::Center);
    slides->name.MaxWidth(320);
    slides->name.TextTrimming(TextTrimming::CharacterEllipsis);
    bar.Children().Append(previous);
    bar.Children().Append(slides->name);
    bar.Children().Append(next);
    bar.Children().Append(exit);
    Grid::SetRow(bar, 1);
    stage.Children().Append(bar);

    auto update = [this](Slides& active) {
        active.name.Text(active.show.page(canvas_.canvas())
                ? wide(active.show.caption())
                : winrt::hstring(L"Cannot draw this view"));
    };
    auto step = [this, weak, update](bool forward) {
        if (auto active = weak.lock(); active && active->show.step(*doc_, forward)) {
            update(*active);
            active->surface.Invalidate();
        }
    };
    auto finish = [this, weak] {
        if (!weak.expired()) {
            end_presentation(false);
        }
    };
    previous.Click([step](auto const&, auto const&) { step(false); });
    next.Click([step](auto const&, auto const&) { step(true); });
    exit.Click([finish](auto const&, auto const&) { finish(); });
    stage.PreviewKeyDown([step, finish](auto const&, KeyRoutedEventArgs const& e) {
        if (key_down(VirtualKey::Control) || key_down(VirtualKey::Menu)
            || key_down(VirtualKey::LeftWindows) || key_down(VirtualKey::RightWindows)) {
            return;
        }
        switch (e.Key()) {
        case VirtualKey::Escape:
            e.Handled(true);
            finish();
            break;
        case VirtualKey::Left:
        case VirtualKey::PageUp:
            e.Handled(true);
            step(false);
            break;
        case VirtualKey::Right:
        case VirtualKey::PageDown:
        case VirtualKey::Space:
            e.Handled(true);
            step(true);
            break;
        default:
            break;
        }
    });
    update(*slides);
    slides_ = slides;
    exit.Loaded([](winrt::Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&) {
        sender.as<Button>().Focus(FocusState::Programmatic);
    });
    window_.Content(stage);
    try {
        auto app = window_.AppWindow();
        auto presenter = app.Presenter();
        if (presenter.Kind() != AppWindowPresenterKind::FullScreen) {
            app.SetPresenter(AppWindowPresenterKind::FullScreen);
            slides->previous = presenter;
        }
    } catch (const winrt::hresult_error&) {
        // The presentation still works at window size if the system refuses full screen.
    }
}

void DocumentWindow::end_presentation(bool closing)
{
    auto slides = std::exchange(slides_, nullptr);
    if (!slides) {
        return;
    }
    slides->surface.RemoveFromVisualTree();
    if (closing) {
        return;
    }
    window_.Content(root_);
    if (slides->show.finish(*doc_)) {
        refresh();
    }
    canvas_.focus();
    if (slides->previous) {
        try {
            window_.AppWindow().SetPresenter(slides->previous);
        } catch (const winrt::hresult_error&) {
            flash("Could not restore the previous window size", true);
        }
    }
}

} // namespace dd::winui
