#pragma once

// Gives a view its automation id (host/automation_ids.hpp), the id the end-to-end tests find it by
// through the macOS accessibility API.

#import <AppKit/AppKit.h>

#include <string_view>

namespace dd::mac {

/// Sets a control's accessibilityIdentifier, which the accessibility API shows as its
/// AXIdentifier. It leaves the view's own `identifier` alone: the panels use that for field keys.
inline void set_automation_id(NSView* view, std::string_view identifier)
{
    view.accessibilityIdentifier = [[NSString alloc] initWithBytes:identifier.data()
                                                            length:identifier.size()
                                                          encoding:NSUTF8StringEncoding];
}

/// The same for a container (a panel, a composite field), which is a plain NSView the
/// accessibility API would skip with its identifier: it becomes a group called `label`, and its
/// children stay reachable inside it.
inline void set_group_automation_id(NSView* view, std::string_view identifier, NSString* label)
{
    set_automation_id(view, identifier);
    view.accessibilityElement = YES;
    view.accessibilityRole = NSAccessibilityGroupRole;
    view.accessibilityLabel = label;
}

} // namespace dd::mac
