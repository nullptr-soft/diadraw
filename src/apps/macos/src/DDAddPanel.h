// The Add panel, left of the canvas: every kind Add offers (dd::host::add_choices), each with its
// picture as the canvas draws it, under a heading per library and category, and a search above
// them. Clicking an entry adds an element of its kind; the panel stays open for the next one.

#pragma once

#import <AppKit/AppKit.h>

@interface DDAddPanel : NSView
/// An entry was clicked: its value, for dd::host::Document::add.
@property (nonatomic, copy) void (^onChoose)(NSString* value);
/// The panel's close button was clicked.
@property (nonatomic, copy) void (^onClose)(void);
/// Clears the search and puts the cursor in it, as the panel opens.
- (void)focusSearch;
@end

/// The panel's width when it is shown.
extern const CGFloat kDDAddPanelWidth;
