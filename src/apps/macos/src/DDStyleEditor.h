// A visual editor for an inline `style "k=v;…"`: a control per key the renderer knows (colour
// wells, steppers, check boxes, pop-ups, bold/italic/underline), from dd::host::style_keys, and an
// Other field for the keys it has no control for. It edits the same text the Style field held:
// every control writes one key and leaves the rest of the text as it was.

#pragma once

#import <AppKit/AppKit.h>

#include <string>

#include "diadraw/model/model.hpp"

namespace dd::mac {
/// A colour as the style keys write it, `#rrggbb` or `#rgb` (dd::host::normalized_color); nil
/// for anything else. The style editor, the theme editors and the inspector's swatches
/// share it.
[[nodiscard]] NSColor* color_of(const std::string& value);
} // namespace dd::mac

@interface DDStyleEditor : NSView
- (instancetype)initWithTarget:(dd::StyleTarget)target;
/// Called after a control changed the style.
@property (nonatomic, copy) void (^onChange)(void);
/// The style as edited.
@property (nonatomic, readonly) NSString* style;
/// True while one of its text fields is being typed in.
@property (nonatomic, readonly) BOOL editing;
/// Shows a style; a field being typed in keeps its text when `keepTyping` is true.
- (void)showStyle:(NSString*)style keepTyping:(BOOL)keepTyping;
/// Closes the colour panel's link to a well, so it does not recolour the next item shown.
- (void)endColorEditing;
/// For scripted tests: sets one key as its control would (`fill`, `lineStyle`, `fontStyle`, …;
/// `other` for the Other field); an empty value puts the control back to its default. False for
/// a key without a control.
- (BOOL)setKey:(NSString*)key to:(NSString*)value;
/// Shows or hides the keys only a port has (StyleKey::port_only), with their section.
- (void)showPortKeys:(BOOL)shown;
/// Shows or hides the keys only an element drawn with a body has (StyleKey::body_only).
- (void)showBodyKeys:(BOOL)shown;
@end
