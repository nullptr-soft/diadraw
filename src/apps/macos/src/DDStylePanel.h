// The model's title and description, and the document's theme and `style` blocks, as fields (see
// dd::host::DocumentFields), in place of the inspector while nothing is selected. The title is a
// text field and the description a text area; the themes are combo boxes of the themes there are;
// the style blocks, a declared theme's keys and its style rules are edited visually
// (DDThemeEditors.h). Every change hands all the fields to `onCommit`.

#pragma once

#import <AppKit/AppKit.h>

#include <optional>

#include "host/field_editors.hpp"
#include "host/styles.hpp"

@interface DDStylePanel : NSView
/// Called with the fields as edited when one of them changes.
@property (nonatomic, copy) void (^onCommit)(const dd::host::DocumentFields& fields);
/// What the theme pickers, the style blocks' and the theme rules' selector pickers offer.
- (void)setChoices:(const dd::host::FieldChoices&)choices;
/// Shows the fields; nothing hides the panel. A field being typed in keeps its text.
- (void)showFields:(const std::optional<dd::host::DocumentFields>&)fields;
/// For scripted tests: sets the field `key` (title, description, theme, view-theme, view-notation,
/// styles, extends, theme-keys, theme-rules) to the whole text `value` and commits it. False when
/// the field is hidden or the key unknown.
- (BOOL)setField:(NSString*)key to:(NSString*)value;
@end
