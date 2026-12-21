// DiaDraw for macOS: an AppKit shell over the C++ core. The menus are built in code; documents are
// .draw files (DDDocument).

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#import "DDDocument.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include "host/about.hpp"
#include "host/canvas_help.hpp"
#include "host/credits.hpp"
#include "host/document.hpp"
#include "host/examples.hpp"
#include "host/feedback.hpp"
#include "host/help_pages.hpp"
#include "host/settings.hpp"


@interface DDAppDelegate : NSObject <NSApplicationDelegate>
@end

@interface DDAppDelegate ()
/// Help › Mouse and Keyboard, kept for the next time.
@property(nonatomic, strong) NSPanel* helpPanel;
@end

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

NSMenuItem* item(NSString* title, SEL action, NSString* key, NSEventModifierFlags flags = NSEventModifierFlagCommand) {
  NSMenuItem* i = [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:key];
  i.keyEquivalentModifierMask = flags;
  return i;
}

NSMenu* submenu(NSMenu* bar, NSString* title) {
  NSMenuItem* top = [[NSMenuItem alloc] initWithTitle:title action:nil keyEquivalent:@""];
  NSMenu* menu = [[NSMenu alloc] initWithTitle:title];
  top.submenu = menu;
  [bar addItem:top];
  return menu;
}

NSMenu* build_menu() {
  NSMenu* bar = [[NSMenu alloc] init];
  NSString* name = @"DiaDraw";

  NSMenu* app = submenu(bar, name);
  [app addItem:item([@"About " stringByAppendingString:name], @selector(showAbout:), @"")];
  [app addItem:NSMenuItem.separatorItem];
  [app addItem:item([@"Hide " stringByAppendingString:name], @selector(hide:), @"h")];
  [app addItem:item(@"Hide Others", @selector(hideOtherApplications:), @"h",
                    NSEventModifierFlagCommand | NSEventModifierFlagOption)];
  [app addItem:item(@"Show All", @selector(unhideAllApplications:), @"")];
  [app addItem:NSMenuItem.separatorItem];
  [app addItem:item([@"Quit " stringByAppendingString:name], @selector(terminate:), @"q")];

  NSMenu* file = submenu(bar, @"File");
  [file addItem:item(@"New", @selector(newDocument:), @"n")];
  [file addItem:item(@"Open…", @selector(openDocument:), @"o")];
  [file addItem:item(@"Import…", @selector(importDiagram:), @"i", NSEventModifierFlagCommand | NSEventModifierFlagShift)];
  [file addItem:item(@"Import Without draw.io Properties…", @selector(importDiagramWithoutDrawioProperties:), @"")];
  NSMenuItem* examplesTop = [[NSMenuItem alloc] initWithTitle:@"Examples" action:nil keyEquivalent:@""];
  NSMenu* examplesMenu = [[NSMenu alloc] initWithTitle:@"Examples"];
  const auto examples = dd::host::examples();
  for (std::size_t i = 0; i < examples.size(); ++i) {
    const auto& e = examples[i];
    NSString* name = [[NSString alloc] initWithBytes:e.name.data() length:e.name.size() encoding:NSUTF8StringEncoding];
    NSMenuItem* entry = item(name, @selector(openExample:), @"");
    entry.tag = static_cast<NSInteger>(i);  // its index in dd::host::examples()
    [examplesMenu addItem:entry];
  }
  examplesTop.submenu = examplesMenu;
  [file addItem:examplesTop];
  [file addItem:NSMenuItem.separatorItem];
  [file addItem:item(@"Close", @selector(performClose:), @"w")];
  [file addItem:item(@"Save…", @selector(saveDocument:), @"s")];
  [file addItem:item(@"Duplicate", @selector(duplicateDocument:), @"s", NSEventModifierFlagCommand | NSEventModifierFlagShift)];
  [file addItem:item(@"Revert To…", @selector(revertDocumentToSaved:), @"")];
  [file addItem:item(@"Cloud Storage…", @selector(showCloudStorage:), @"")];
  [file addItem:NSMenuItem.separatorItem];
  NSMenuItem* exportTop = [[NSMenuItem alloc] initWithTitle:@"Export" action:nil keyEquivalent:@""];
  NSMenu* exportMenu = [[NSMenu alloc] initWithTitle:@"Export"];
  [exportMenu addItem:item(@"SVG…", @selector(exportSVG:), @"")];
  [exportMenu addItem:item(@"PNG…", @selector(exportPNG:), @"")];
  [exportMenu addItem:item(@"PDF…", @selector(exportPDF:), @"")];
  [exportMenu addItem:item(@"draw.io…", @selector(exportDrawio:), @"")];
  [exportMenu addItem:item(@"BPMN…", @selector(exportBPMN:), @"")];
  exportTop.submenu = exportMenu;
  [file addItem:exportTop];

  NSMenu* edit = submenu(bar, @"Edit");
  [edit addItem:item(@"Undo", @selector(undo:), @"z")];
  [edit addItem:item(@"Redo", @selector(redo:), @"z", NSEventModifierFlagCommand | NSEventModifierFlagShift)];
  [edit addItem:NSMenuItem.separatorItem];
  [edit addItem:item(@"Cut", @selector(cut:), @"x")];
  [edit addItem:item(@"Copy", @selector(copy:), @"c")];
  [edit addItem:item(@"Paste", @selector(paste:), @"v")];
  [edit addItem:item(@"Delete", @selector(delete:), @"")];
  [edit addItem:item(@"Select All", @selector(selectAll:), @"a")];
  [edit addItem:item(@"Clear Canvas", @selector(clearCanvas:), @"")];
  [edit addItem:NSMenuItem.separatorItem];
  // F2, as VS Code and the other apps rename: the element named at the text cursor, or the one
  // selected on the canvas.
  unichar f2 = NSF2FunctionKey;
  [edit addItem:item(@"Rename Element…", @selector(renameElement:), [NSString stringWithCharacters:&f2 length:1], 0)];
  [edit addItem:item(@"Add Port", @selector(addPort:), @"")];
  [edit addItem:item(@"Size to Fit Content", @selector(fitToContent:), @"=",
                     NSEventModifierFlagCommand | NSEventModifierFlagOption)];
  [edit addItem:item(@"Draw as Connectors…", @selector(drawAsConnectors:), @"")];
  [edit addItem:item(@"Draw as Line", @selector(drawAsLine:), @"")];
  [edit addItem:NSMenuItem.separatorItem];
  // The text: Format Document (⇧⌥F, as in VS Code and the web app) and its settings.
  [edit addItem:item(@"Format Document", @selector(formatDocument:), @"f",
                     NSEventModifierFlagShift | NSEventModifierFlagOption)];
  NSMenuItem* indentTop = [[NSMenuItem alloc] initWithTitle:@"Indent Size" action:nil keyEquivalent:@""];
  NSMenu* indents = [[NSMenu alloc] initWithTitle:@"Indent Size"];
  for (int size : dd::host::kIndentSizes) {
    NSMenuItem* entry = item([NSString stringWithFormat:@"%d", size], @selector(chooseIndentSize:), @"");
    entry.tag = size;
    [indents addItem:entry];
  }
  indentTop.submenu = indents;
  [edit addItem:indentTop];
  NSMenuItem* wrapTop = [[NSMenuItem alloc] initWithTitle:@"Wrap Properties" action:nil keyEquivalent:@""];
  NSMenu* wraps = [[NSMenu alloc] initWithTitle:@"Wrap Properties"];
  for (std::size_t i = 0; i < std::size(dd::host::kWrapChoices); ++i) {
    const std::string_view label = dd::host::kWrapChoices[i].label;
    NSMenuItem* entry = item([[NSString alloc] initWithBytes:label.data() length:label.size() encoding:NSUTF8StringEncoding],
                             @selector(chooseWrap:), @"");
    entry.tag = static_cast<NSInteger>(i);
    [wraps addItem:entry];
  }
  wrapTop.submenu = wraps;
  [edit addItem:wrapTop];
  [edit addItem:item(@"Group Statements", @selector(toggleGroupStatements:), @"")];
  [edit addItem:NSMenuItem.separatorItem];
  [edit addItem:item(@"Find…", @selector(performFindPanelAction:), @"f")];

  NSMenu* view = submenu(bar, @"View");
  [view addItem:item(@"Zoom In", @selector(zoomIn:), @"+")];
  [view addItem:item(@"Zoom Out", @selector(zoomOut:), @"-")];
  [view addItem:item(@"Actual Size", @selector(zoomActual:), @"0")];
  [view addItem:item(@"Zoom to Fit", @selector(zoomToFit:), @"h", NSEventModifierFlagCommand | NSEventModifierFlagShift)];
  [view addItem:NSMenuItem.separatorItem];
  [view addItem:item(@"New View…", @selector(newView:), @"n", NSEventModifierFlagCommand | NSEventModifierFlagOption)];
  [view addItem:item(@"Rename View…", @selector(renameView:), @"")];
  [view addItem:item(@"Remove View", @selector(removeView:), @"")];
  [view addItem:item(@"Open Inside", @selector(openInside:), @"")];
  [view addItem:NSMenuItem.separatorItem];
  [view addItem:item(@"Show Grid", @selector(toggleGrid:), @"'")];
  NSMenuItem* sizeTop = [[NSMenuItem alloc] initWithTitle:@"Grid Size" action:nil keyEquivalent:@""];
  NSMenu* sizes = [[NSMenu alloc] initWithTitle:@"Grid Size"];
  for (int size : {5, 10, 20, 40}) {
    NSMenuItem* entry = item([NSString stringWithFormat:@"%d", size], @selector(chooseGridSize:), @"");
    entry.tag = size;
    [sizes addItem:entry];
  }
  sizeTop.submenu = sizes;
  [view addItem:sizeTop];
  [view addItem:NSMenuItem.separatorItem];
  // The window's two sides, as VS Code's side bars: ⌘B the text, ⌥⌘B the properties.
  [view addItem:item(@"Show Text Pane", @selector(toggleTextPane:), @"b")];
  [view addItem:item(@"Show Properties Panel", @selector(toggleProperties:), @"b",
                     NSEventModifierFlagCommand | NSEventModifierFlagOption)];
  [view addItem:NSMenuItem.separatorItem];
  [view addItem:item(@"Enter Full Screen", @selector(toggleFullScreen:), @"f",
                     NSEventModifierFlagCommand | NSEventModifierFlagControl)];

  NSMenu* window = submenu(bar, @"Window");
  [window addItem:item(@"Minimize", @selector(performMiniaturize:), @"m")];
  [window addItem:item(@"Zoom", @selector(performZoom:), @"")];
  NSApp.windowsMenu = window;

  NSMenu* help = submenu(bar, @"Help");
  // Help's pages on the website (host/help_pages.hpp), opened in the browser.
  for (std::size_t i = 0; i < dd::host::kHelpPages.size(); ++i) {
    const auto& page = dd::host::kHelpPages[i];
    NSMenuItem* entry = item(ns(std::string(page.title)), @selector(openHelpPage:), @"");
    entry.tag = static_cast<NSInteger>(i);  // its index in dd::host::kHelpPages
    entry.toolTip = ns(std::string(page.about));
    [help addItem:entry];
  }
  [help addItem:NSMenuItem.separatorItem];
  // ⌘? is the Mac's key for an app's help.
  [help addItem:item(@"Mouse and Keyboard", @selector(showCanvasHelp:), @"?")];
  [help addItem:NSMenuItem.separatorItem];
  [help addItem:item(@"Report a Bug…", @selector(reportBug:), @"")];
  [help addItem:item(@"Give Feedback…", @selector(sendFeedback:), @"")];
  NSApp.helpMenu = help;
  return bar;
}

}  // namespace

@implementation DDAppDelegate

/// DiaDraw › About DiaDraw: the standard panel (name, version and copyright from the bundle) with
/// the licence and the open-source software the app ships, each linked, as its credits.
- (void)showAbout:(id)sender {
  NSMutableParagraphStyle* centered = [[NSMutableParagraphStyle alloc] init];
  centered.alignment = NSTextAlignmentCenter;
  NSDictionary* body = @{
    NSFontAttributeName : [NSFont systemFontOfSize:NSFont.smallSystemFontSize],
    NSForegroundColorAttributeName : NSColor.labelColor,
    NSParagraphStyleAttributeName : centered,
  };
  NSDictionary* heading = @{
    NSFontAttributeName : [NSFont boldSystemFontOfSize:NSFont.smallSystemFontSize],
    NSForegroundColorAttributeName : NSColor.labelColor,
    NSParagraphStyleAttributeName : centered,
  };
  auto append = [](NSMutableAttributedString* out, NSString* s, NSDictionary* attributes) {
    [out appendAttributedString:[[NSAttributedString alloc] initWithString:s attributes:attributes]];
  };
  auto link = [&](NSMutableAttributedString* out, NSString* s, NSString* url) {
    NSMutableDictionary* attributes = [body mutableCopy];
    if (NSURL* u = [NSURL URLWithString:url]) attributes[NSLinkAttributeName] = u;
    append(out, s, attributes);
  };
  NSMutableAttributedString* credits = [[NSMutableAttributedString alloc] init];
  append(credits, [ns(dd::host::kSummary) stringByAppendingString:@"\nFree software under the "], body);
  link(credits, ns(dd::host::kLicense), ns(dd::host::kLicenseUrl));
  append(credits, @".\n\n", body);
  append(credits, @"Open-source software\n", heading);
  for (const auto& credit : dd::host::credits_for("macos")) {
    link(credits, ns(dd::host::credit_label(credit)), ns(credit.url));
    append(credits, @"\n", body);
  }
  append(credits, @"\n", body);
  link(credits, @"Everything DiaDraw uses, and what for", ns(dd::host::kCreditsUrl));
  [NSApp orderFrontStandardAboutPanelWithOptions:@{NSAboutPanelOptionCredits : credits}];
}

- (void)applicationWillFinishLaunching:(NSNotification*)note {
  NSApp.mainMenu = build_menu();
}

- (void)applicationDidFinishLaunching:(NSNotification*)note {
  // For tests: DIADRAW_SNAPSHOT=<file.png> writes the front window to a PNG and quits.
  const char* snapshot = getenv("DIADRAW_SNAPSHOT");
  // A normal launch comes to the front with its window key, so the first click or keystroke goes to
  // the diagram. Launch Services only does this for some launches (not for the binary run from a
  // terminal or an IDE, and not always for a window restored minimized). The documents open during
  // launch, so wait one turn of the run loop for their windows. Test runs stay in the background.
  if (!snapshot && !getenv("DIADRAW_SCRIPT"))
    dispatch_async(dispatch_get_main_queue(), ^{ [self bringToFront]; });
  // DIADRAW_SCRIPT=<file> runs canvas gestures from the file and writes a log to <file>.log first.
  if (const char* script = getenv("DIADRAW_SCRIPT")) {
    NSString* path = [NSString stringWithUTF8String:script];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
      DDDocument* doc = NSDocumentController.sharedDocumentController.documents.firstObject;
      NSString* log = [doc runScript:[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil]];
      [log writeToFile:[path stringByAppendingString:@".log"] atomically:YES encoding:NSUTF8StringEncoding error:nil];
      if (!snapshot) [NSApp terminate:nil];
    });
  }
  if (!snapshot) return;
  NSString* target = [NSString stringWithUTF8String:snapshot];
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
    NSWindow* window = NSApp.orderedWindows.firstObject;
    NSView* view = window.contentView;
    NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:target atomically:YES];
    [NSApp terminate:nil];
  });
}

- (void)bringToFront {
  NSWindow* window = NSDocumentController.sharedDocumentController.currentDocument.windowForSheet;
  if (!window) window = NSDocumentController.sharedDocumentController.documents.firstObject.windowForSheet;
  if (window.miniaturized) [window deminiaturize:nil];
  [window makeKeyAndOrderFront:nil];
  if (@available(macOS 14.0, *))
    [NSApp activate];
  else
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldOpenUntitledFile:(NSApplication*)sender {
  return YES;
}

/// Opens the issue form for `kind` in the browser, with the app, version and macOS version filled in.
- (void)openFeedback:(dd::host::FeedbackKind)kind {
  NSOperatingSystemVersion v = NSProcessInfo.processInfo.operatingSystemVersion;
  std::string os = "macOS " + std::to_string(v.majorVersion) + "." + std::to_string(v.minorVersion);
  if (v.patchVersion) os += "." + std::to_string(v.patchVersion);
  [self openAddress:dd::host::feedback_url(kind, {"macOS", os}) why:@"Open this address to report it:"];
}

/// Help › DiaDraw in Nine Ideas, Tutorial, Language Reference, User Guide and Libraries: the page
/// on the website, in the browser.
- (IBAction)openHelpPage:(NSMenuItem*)sender {
  if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= dd::host::kHelpPages.size()) return;
  [self openAddress:dd::host::help_page_url(dd::host::kHelpPages[static_cast<std::size_t>(sender.tag)])
                why:@"Open this address to read it:"];
}

/// Opens `address` in the browser. When no browser opens, shows it with `why` above it and a button
/// that copies it.
- (void)openAddress:(const std::string&)address why:(NSString*)why {
  NSString* url = ns(address);
  NSURL* link = [NSURL URLWithString:url];
  if (link && [NSWorkspace.sharedWorkspace openURL:link]) return;
  // No browser opened: show the address so it can be copied.
  NSAlert* alert = [[NSAlert alloc] init];
  alert.messageText = @"Could not open a web browser";
  alert.informativeText = [[why stringByAppendingString:@"\n"] stringByAppendingString:url];
  [alert addButtonWithTitle:@"Copy Address"];
  [alert addButtonWithTitle:@"Close"];
  if ([alert runModal] == NSAlertFirstButtonReturn) {
    [NSPasteboard.generalPasteboard clearContents];
    [NSPasteboard.generalPasteboard setString:url forType:NSPasteboardTypeString];
  }
}

/// Help › Mouse and Keyboard, and the toolbar's Help button: what the canvas does with the mouse
/// and the keyboard (host/canvas_help.hpp), a heading and a two-column list per section.
/// Not showHelp:, which NSApplication implements itself and answers before its delegate.
- (IBAction)showCanvasHelp:(id)sender {
  if (!self.helpPanel) {
    constexpr CGFloat kWidth = 580, kKeys = 230;  // the panel's width and the keys' column
    NSFont* font = [NSFont systemFontOfSize:NSFont.systemFontSize];
    NSMutableParagraphStyle* rows = [[NSMutableParagraphStyle alloc] init];
    rows.tabStops = @[ [[NSTextTab alloc] initWithTextAlignment:NSTextAlignmentLeft location:kKeys options:@{}] ];
    rows.headIndent = kKeys;  // what a line does wraps under itself, not under the keys
    rows.paragraphSpacing = 4;
    NSMutableParagraphStyle* headings = [[NSMutableParagraphStyle alloc] init];
    headings.paragraphSpacingBefore = 10;
    headings.paragraphSpacing = 4;
    NSDictionary* heading = @{
      NSFontAttributeName : [NSFont boldSystemFontOfSize:NSFont.systemFontSize],
      NSForegroundColorAttributeName : NSColor.labelColor,
      NSParagraphStyleAttributeName : headings,
    };
    NSDictionary* keys = @{
      NSFontAttributeName : font,
      NSForegroundColorAttributeName : NSColor.secondaryLabelColor,
      NSParagraphStyleAttributeName : rows,
    };
    NSDictionary* action = @{
      NSFontAttributeName : font,
      NSForegroundColorAttributeName : NSColor.labelColor,
      NSParagraphStyleAttributeName : rows,
    };
    auto append = [](NSMutableAttributedString* out, NSString* s, NSDictionary* attributes) {
      [out appendAttributedString:[[NSAttributedString alloc] initWithString:s attributes:attributes]];
    };
    NSMutableAttributedString* body = [[NSMutableAttributedString alloc] init];
    for (const auto& section : dd::host::canvas_help(dd::host::HelpKeys::mac)) {
      append(body, [ns(section.title) stringByAppendingString:@"\n"], heading);
      for (const auto& entry : section.entries) {
        append(body, ns(entry.keys), keys);
        append(body, [@"\t" stringByAppendingString:[ns(entry.action) stringByAppendingString:@"\n"]], action);
      }
    }
    // AppKit's ready-made scrolling text view: it grows with its text and wraps to the width.
    NSScrollView* scroll = [NSTextView scrollableTextView];
    NSTextView* view = scroll.documentView;
    view.editable = NO;
    view.selectable = YES;
    view.drawsBackground = NO;
    view.textContainerInset = NSMakeSize(16, 12);
    [view.textStorage setAttributedString:body];
    scroll.drawsBackground = NO;
    scroll.hasVerticalScroller = YES;
    // Tall enough for the whole list, measured by the view's own layout at the panel's width;
    // past 640 points it scrolls.
    scroll.frame = NSMakeRect(0, 0, kWidth, 640);
    [view.layoutManager ensureLayoutForTextContainer:view.textContainer];
    CGFloat used = NSHeight([view.layoutManager usedRectForTextContainer:view.textContainer]) +
                   2 * view.textContainerInset.height;
    CGFloat height = std::min<CGFloat>(std::ceil(used), 640);
    scroll.frame = NSMakeRect(0, 0, kWidth, height);
    NSPanel* panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, kWidth, height)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                  backing:NSBackingStoreBuffered
                                                    defer:YES];
    panel.title = @"Mouse and Keyboard";
    panel.releasedWhenClosed = NO;
    panel.hidesOnDeactivate = NO;
    panel.contentView = scroll;
    [panel center];
    self.helpPanel = panel;
  }
  [self.helpPanel makeKeyAndOrderFront:sender];
}

- (IBAction)reportBug:(id)sender {
  [self openFeedback:dd::host::FeedbackKind::Bug];
}

- (IBAction)sendFeedback:(id)sender {
  [self openFeedback:dd::host::FeedbackKind::Feedback];
}

/// File › Examples: the example opens as a new, untitled document.
- (IBAction)openExample:(NSMenuItem*)sender {
  const auto examples = dd::host::examples();
  if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= examples.size()) return;
  const dd::host::Example& example = examples[static_cast<std::size_t>(sender.tag)];
  [self openUntitledWithText:[[NSString alloc] initWithBytes:example.source.data()
                                                       length:example.source.size()
                                                     encoding:NSUTF8StringEncoding]
                      report:nil];
}

/// A new, untitled document showing `text`, with an import report in its status line if any.
- (void)openUntitledWithText:(NSString*)text report:(NSString*)report {
  NSError* error = nil;
  DDDocument* doc = [NSDocumentController.sharedDocumentController makeUntitledDocumentOfType:@"com.diadraw.draw"
                                                                                        error:&error];
  if (!doc) return;
  doc.initialText = text;
  if (report) doc.importReport = report;
  [NSDocumentController.sharedDocumentController addDocument:doc];
  [doc makeWindowControllers];
  [doc showWindows];
}

- (IBAction)importDiagram:(id)sender {
  [self importKeepingDrawioProperties:YES];
}

/// Import, leaving out the drawio.* properties other than drawio.id.
- (IBAction)importDiagramWithoutDrawioProperties:(id)sender {
  [self importKeepingDrawioProperties:NO];
}

- (void)importKeepingDrawioProperties:(BOOL)keep {
  NSOpenPanel* panel = [NSOpenPanel openPanel];
  panel.message = @"Import a Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN file";
  if ([panel runModal] != NSModalResponseOK) return;
  auto result = dd::host::import_file(panel.URL.path.UTF8String, keep);
  if (!result) {
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = [NSString stringWithUTF8String:result.error().message.c_str()];
    [alert runModal];
    return;
  }
  [self openUntitledWithText:[NSString stringWithUTF8String:result->text.c_str()]
                      report:result->report.empty() ? nil : [NSString stringWithUTF8String:result->report.c_str()]];
}

@end

int main(int argc, const char* argv[]) {
  @autoreleasepool {
    NSApplication* app = NSApplication.sharedApplication;
    // Test runs (a script or a snapshot) happen while someone may be typing in another app: run in
    // the background, never take focus, and ignore real keyboard and mouse input. Scripts post
    // their events straight to the views, so they are not affected.
    if (getenv("DIADRAW_SCRIPT") || getenv("DIADRAW_SNAPSHOT")) {
      app.activationPolicy = NSApplicationActivationPolicyAccessory;
      [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskAny
                                            handler:^NSEvent*(NSEvent* event) {
                                              switch (event.type) {
                                                case NSEventTypeKeyDown:
                                                case NSEventTypeKeyUp:
                                                case NSEventTypeFlagsChanged:
                                                case NSEventTypeLeftMouseDown:
                                                case NSEventTypeLeftMouseUp:
                                                case NSEventTypeLeftMouseDragged:
                                                case NSEventTypeRightMouseDown:
                                                case NSEventTypeRightMouseUp:
                                                case NSEventTypeScrollWheel:
                                                case NSEventTypeMagnify: return nil;
                                                default: return event;
                                              }
                                            }];
    }
    DDAppDelegate* delegate = [[DDAppDelegate alloc] init];
    app.delegate = delegate;
    if (!getenv("DIADRAW_SCRIPT") && !getenv("DIADRAW_SNAPSHOT"))
      [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    return NSApplicationMain(argc, argv);
  }
}
