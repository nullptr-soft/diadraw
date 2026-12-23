#pragma once

// Gives a control its automation id (host/automation_ids.hpp), the id the end-to-end tests find it
// by through UI Automation.

#include "winrt.hpp"

#include <winrt/Microsoft.UI.Xaml.Automation.Peers.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>

#include <string_view>

namespace dd::winui {

/// Sets the element's AutomationProperties.AutomationId, which UI Automation shows as its
/// AutomationId.
inline void set_automation_id(
    winrt::Microsoft::UI::Xaml::DependencyObject const& element, std::string_view id)
{
    winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetAutomationId(
        element, winrt::to_hstring(id));
}

namespace detail {

    /// What UI Automation sees of a GroupPanel: a Group, with the panel's automation id and name,
    /// and the panel's controls inside it.
    struct GroupPeer
        : winrt::Microsoft::UI::Xaml::Automation::Peers::FrameworkElementAutomationPeerT<
              GroupPeer> {
        explicit GroupPeer(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner)
            : FrameworkElementAutomationPeerT<GroupPeer>(owner)
        {
        }
        winrt::Microsoft::UI::Xaml::Automation::Peers::AutomationControlType
        GetAutomationControlTypeCore()
        {
            return winrt::Microsoft::UI::Xaml::Automation::Peers::AutomationControlType::Group;
        }
        // A class defined without IDL has no runtime class name of its own to show.
        winrt::hstring GetClassNameCore() { return L"StackPanel"; }
        // In the control view, where the tests search by id, whatever the framework's default.
        bool IsControlElementCore() { return true; }
        bool IsContentElementCore() { return true; }
    };

    /// A StackPanel with an automation peer: a plain Panel (or Border) has none, so UI Automation
    /// skips it and shows neither its automation id nor its name, only its controls.
    struct GroupPanel : winrt::Microsoft::UI::Xaml::Controls::StackPanelT<GroupPanel> {
        winrt::Microsoft::UI::Xaml::Automation::Peers::AutomationPeer OnCreateAutomationPeer()
        {
            return winrt::make<GroupPeer>(*this);
        }
    };

} // namespace detail

/// A StackPanel that UI Automation shows as a group (as macOS shows an NSView with the group
/// role): for a panel or a field made of several controls whose automation id the end-to-end
/// tests look for. Use it in place of a StackPanel or a Border (StackPanel draws a background,
/// border, corners and padding as a Border does).
[[nodiscard]] inline winrt::Microsoft::UI::Xaml::Controls::StackPanel group_panel()
{
    return winrt::make<detail::GroupPanel>();
}

/// Sets a group's automation id and its name, what a screen reader says for it.
inline void set_group_automation_id(winrt::Microsoft::UI::Xaml::DependencyObject const& group,
    std::string_view id, std::string_view name)
{
    set_automation_id(group, id);
    winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
        group, winrt::to_hstring(name));
}

} // namespace dd::winui
