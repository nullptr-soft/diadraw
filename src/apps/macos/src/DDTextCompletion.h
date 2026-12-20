// Completion in the text pane: a borderless panel under the word being typed, with what fits there
// (dd::complete::Completer decides when it opens, what it holds and what an accepted item
// writes, as in the other apps). It opens by itself after `:` `.` `=` `[` `"`, a space, or a
// word's first letter when anything fits, and on ⌥Esc (Complete); ↑ ↓, Page Up and Page Down move
// the selection, Return or Tab (or a click) accept it, and Esc closes it. The text view keeps the
// focus, so typing filters the list. The document's text view delegate hands it what it sees.

#pragma once

#import <AppKit/AppKit.h>

#include "diadraw/canvas/script.hpp"
#include "diadraw/complete/completer.hpp"

@interface DDTextCompletion : NSObject <NSTableViewDataSource, NSTableViewDelegate>

/// `source` is the document's completion (dd::host::Document::complete).
- (instancetype)initWithTextView:(NSTextView*)view source:(dd::complete::Completer::Source)source;

/// From textView:shouldChangeTextInRange:replacementString:, before the text changes: what is
/// typed (`string` is nil for an attribute change).
- (void)willReplaceRange:(NSRange)range with:(NSString*)string;
/// From textDidChange:, after the change `willReplaceRange:with:` announced. `appEdit` is set for a
/// change the app made (an edit on the canvas), which closes the list.
- (void)textChanged:(BOOL)appEdit;
/// From textViewDidChangeSelection:.
- (void)selectionDidChange;
/// From textView:doCommandBySelector:: YES when the list took the command (moveUp:, moveDown:,
/// the page commands, insertNewline:, insertTab:, cancelOperation:, and complete: for ⌥Esc).
- (BOOL)doCommandBySelector:(SEL)selector;
- (void)close;
/// The list as it shows, for the gesture tests.
- (dd::canvas::CompletionList)list;

@end
