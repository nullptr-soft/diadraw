// DiaDraw for macOS: an AppKit shell over the C++ core. The menus are built in code; documents are
// .draw files (DDDocument).

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#import "DDDocument.h"

#include "diadraw/base/text.hpp"
#include "host/about.hpp"
#include "host/canvas_help.hpp"
#include "host/commands.hpp"
#include "host/credits.hpp"
#include "host/document.hpp"
#include "host/examples.hpp"
#include "host/feedback.hpp"
#include "host/help_pages.hpp"
#include "host/settings.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <vector>

@interface DDAppDelegate : NSObject <NSApplicationDelegate>
@end

@interface DDAppDelegate ()
/// Help › Mouse and Keyboard, kept for the next time.
@property (nonatomic, strong) NSPanel* helpPanel;
@end

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

NSMenuItem* item(NSString* title, SEL action, NSString* key,
    NSEventModifierFlags flags = NSEventModifierFlagCommand)
{
    NSMenuItem* i = [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:key];
    i.keyEquivalentModifierMask = flags;
    return i;
}

NSMenu* submenu(NSMenu* bar, NSString* title)
{
    NSMenuItem* top = [[NSMenuItem alloc] initWithTitle:title action:nil keyEquivalent:@""];
    NSMenu* menu = [[NSMenu alloc] initWithTitle:title];
    top.submenu = menu;
    [bar addItem:top];
    return menu;
}

/// What the table (host/commands.hpp) asks of the Mac app that it does not have, one line each:
/// a test script's log starts with them, so that every gesture test fails until each is there.
std::vector<std::string>& missing_commands()
{
    static std::vector<std::string> missing;
    return missing;
}

void missing_command(const std::string& id)
{
    missing_commands().push_back("no action for the command " + id);
}

/// The action each command of the table runs here. Save As is the Mac's Duplicate (documents save
/// themselves in place). About is not here: it is the DiaDraw menu's, as on every Mac.
SEL command_action(std::string_view id)
{
    static const std::map<std::string_view, SEL> actions = {
        { "new", @selector(newDocument:) },
        { "open", @selector(openDocument:) },
        { "import", @selector(importDiagram:) },
        { "import-without-drawio-properties", @selector(importDiagramWithoutDrawioProperties:) },
        { "save", @selector(saveDocument:) },
        { "save-as", @selector(duplicateDocument:) },
        { "cloud", @selector(showCloudStorage:) },
        { "share", @selector(shareLink:) },
        { "undo", @selector(undo:) },
        { "redo", @selector(redo:) },
        { "clear-canvas", @selector(clearCanvas:) },
        { "rename-element", @selector(renameElement:) },
        { "add-shape", @selector(addShape:) },
        { "add-port", @selector(addPort:) },
        { "add-provided-interface", @selector(addProvidedInterface:) },
        { "add-required-interface", @selector(addRequiredInterface:) },
        { "switch-interface", @selector(switchInterfaceLine:) },
        { "fit", @selector(fitToContent:) },
        { "draw-connectors", @selector(drawAsConnectors:) },
        { "draw-line", @selector(drawAsLine:) },
        { "format", @selector(formatDocument:) },
        { "check-notation", @selector(toggleCheckNotation:) },
        { "group-statements", @selector(toggleGroupStatements:) },
        { "text-pane", @selector(toggleTextPane:) },
        { "properties-panel", @selector(toggleProperties:) },
        { "grid", @selector(toggleGrid:) },
        { "guides", @selector(toggleGuides:) },
        { "zoom-in", @selector(zoomIn:) },
        { "zoom-out", @selector(zoomOut:) },
        { "zoom-actual", @selector(zoomActual:) },
        { "present", @selector(presentDiagram:) },
        { "zoom-fit", @selector(zoomToFit:) },
        { "new-view", @selector(newView:) },
        { "new-scenario", @selector(newScenario:) },
        { "rename-view", @selector(renameView:) },
        { "remove-view", @selector(removeView:) },
        { "open-inside", @selector(openInside:) },
        { "help", @selector(showCanvasHelp:) },
        { "report-bug", @selector(reportBug:) },
        { "send-feedback", @selector(sendFeedback:) },
    };
    auto found = actions.find(id);
    return found == actions.end() ? nullptr : found->second;
}

/// Whether anything in the responder chain the menus reach can run `action`.
bool handled(SEL action)
{
    for (Class c : { DDDocument.class, DDAppDelegate.class, NSDocumentController.class,
             NSWindow.class, NSTextView.class }) {
        if ([c instancesRespondToSelector:action]) {
            return true;
        }
    }
    return false;
}

/// The item's key and modifiers for `command`'s shortcut on a Mac (host/commands.hpp).
void set_shortcut(NSMenuItem* entry, const dd::host::Command& command)
{
    auto keys = command.shortcut_keys(dd::host::App::mac);
    if (!keys) {
        return;
    }
    NSString* key = nil;
    const std::string& k = keys->key;
    if (k.size() == 1) {
        // A letter is its small letter, Shift held or not, as AppKit wants it.
        key = ns(std::string(1, dd::ascii_lower(k[0])));
    } else if (k == "Plus") {
        key = @"+";
    } else if (k == "Minus") {
        key = @"-";
    } else if (auto n = dd::host::function_key(k)) {
        unichar f = static_cast<unichar>(NSF1FunctionKey + *n - 1);
        key = [NSString stringWithCharacters:&f length:1];
    }
    if (!key) {
        return;
    }
    NSEventModifierFlags flags = 0;
    if (keys->primary) {
        flags |= NSEventModifierFlagCommand;
    }
    if (keys->shift) {
        flags |= NSEventModifierFlagShift;
    }
    if (keys->alt) {
        flags |= NSEventModifierFlagOption;
    }
    if (keys->ctrl) {
        flags |= NSEventModifierFlagControl;
    }
    entry.keyEquivalent = key;
    entry.keyEquivalentModifierMask = flags;
}

/// The entries of a submenu or list command, filled from the host's lists, or nil for one the Mac
/// app does not know.
NSMenu* entries_of(std::string_view id, NSString* title)
{
    NSMenu* menu = [[NSMenu alloc] initWithTitle:title];
    if (id == "examples") {
        const auto examples = dd::host::examples();
        for (std::size_t i = 0; i < examples.size(); ++i) {
            NSMenuItem* entry
                = item(ns(std::string(examples[i].name)), @selector(openExample:), @"");
            entry.tag = static_cast<NSInteger>(i); // its index in dd::host::examples()
            [menu addItem:entry];
        }
    } else if (id == "export") {
        [menu addItem:item(@"SVG…", @selector(exportSVG:), @"")];
        [menu addItem:item(@"PNG…", @selector(exportPNG:), @"")];
        [menu addItem:item(@"PDF…", @selector(exportPDF:), @"")];
        [menu addItem:item(@"draw.io…", @selector(exportDrawio:), @"")];
        [menu addItem:item(@"BPMN…", @selector(exportBPMN:), @"")];
    } else if (id == "indent-size") {
        for (int size : dd::host::kIndentSizes) {
            NSMenuItem* entry
                = item([NSString stringWithFormat:@"%d", size], @selector(chooseIndentSize:), @"");
            entry.tag = size;
            [menu addItem:entry];
        }
    } else if (id == "wrap-properties") {
        for (std::size_t i = 0; i < std::size(dd::host::kWrapChoices); ++i) {
            NSMenuItem* entry = item(
                ns(std::string(dd::host::kWrapChoices[i].label)), @selector(chooseWrap:), @"");
            entry.tag = static_cast<NSInteger>(i);
            [menu addItem:entry];
        }
    } else if (id == "grid-size") {
        for (int size : dd::host::kGridSizes) {
            NSMenuItem* entry
                = item([NSString stringWithFormat:@"%d", size], @selector(chooseGridSize:), @"");
            entry.tag = size;
            [menu addItem:entry];
        }
    } else if (id == "help-pages") {
        // Help's pages on the website (host/help_pages.hpp), opened in the browser.
        for (std::size_t i = 0; i < dd::host::kHelpPages.size(); ++i) {
            const auto& page = dd::host::kHelpPages[i];
            NSMenuItem* entry = item(ns(std::string(page.title)), @selector(openHelpPage:), @"");
            entry.tag = static_cast<NSInteger>(i); // its index in dd::host::kHelpPages
            entry.toolTip = ns(std::string(page.about));
            [menu addItem:entry];
        }
    } else {
        return nil;
    }
    return menu;
}

/// Whether something answers every entry's action in `entries`.
bool entries_handled(NSMenu* entries)
{
    for (NSMenuItem* entry in entries.itemArray) {
        if (!entry.action || !handled(entry.action)) {
            return false;
        }
    }
    return true;
}

/// Adds `command` to `menu` as a Mac shows it: an item, a submenu or the items of its list. A
/// command whose action nothing answers is still added (the check could be wrong about AppKit's
/// own) and named in missing_commands(), for the tests.
void add_command(NSMenu* menu, const dd::host::Command& command)
{
    NSString* label = ns(command.label);
    switch (command.kind) {
    case dd::host::CommandKind::run:
    case dd::host::CommandKind::toggle: {
        SEL action = command_action(command.id);
        if (!action) {
            return missing_command(command.id);
        }
        if (!handled(action)) {
            missing_command(command.id);
        }
        // Save As is Duplicate here, which opens a copy rather than saving to another file.
        const bool duplicate = command.id == "save-as";
        NSMenuItem* entry = item(duplicate ? @"Duplicate" : label, action, @"");
        // Shift+A is a printable character. Only the canvas handles it.
        if (command.id != "add-shape") {
            set_shortcut(entry, command);
        }
        if (!command.tip.empty() && !duplicate) {
            entry.toolTip = ns(command.tip);
        }
        [menu addItem:entry];
        return;
    }
    case dd::host::CommandKind::submenu: {
        NSMenu* entries = entries_of(command.id, label);
        if (!entries) {
            return missing_command(command.id);
        }
        if (!entries_handled(entries)) {
            missing_command(command.id);
        }
        NSMenuItem* top = [[NSMenuItem alloc] initWithTitle:label action:nil keyEquivalent:@""];
        if (!command.tip.empty()) {
            top.toolTip = ns(command.tip);
        }
        top.submenu = entries;
        [menu addItem:top];
        return;
    }
    case dd::host::CommandKind::inline_list: {
        NSMenu* entries = entries_of(command.id, label);
        if (!entries) {
            return missing_command(command.id);
        }
        if (!entries_handled(entries)) {
            missing_command(command.id);
        }
        for (NSMenuItem* entry in [entries.itemArray copy]) {
            [entries removeItem:entry];
            [menu addItem:entry];
        }
        return;
    }
    }
}

/// Adds a separator unless `menu` is empty or ends with one.
void separate(NSMenu* menu)
{
    if (menu.numberOfItems > 0 && !menu.itemArray.lastObject.isSeparatorItem) {
        [menu addItem:NSMenuItem.separatorItem];
    }
}

/// The Window menu, every Mac app's.
void add_window_menu(NSMenu* bar)
{
    NSMenu* window = submenu(bar, @"Window");
    [window addItem:item(@"Minimize", @selector(performMiniaturize:), @"m")];
    [window addItem:item(@"Zoom", @selector(performZoom:), @"")];
    NSApp.windowsMenu = window;
}

NSMenu* build_menu()
{
    missing_commands().clear();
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

    // File, Edit, View and Help from the table, with the Mac's own items where every Mac app has
    // them: Close and Revert beside Save and Duplicate, the clipboard below Undo and Redo, Find at
    // the end of Edit, Enter Full Screen at the end of View, and the Window menu before Help. Each
    // is placed by a command of the table; one the table no longer has is named in the tests' log.
    struct Anchor {
        std::string_view id;
        const char* what;
        const dd::host::CommandMenu* menu;
        bool reached = false;
    };
    Anchor anchors[] = {
        { "save", "Close", nullptr },
        { "save-as", "Revert To", nullptr },
        { "redo", "the clipboard", nullptr },
        { "undo", "Find", nullptr },
        { "zoom-in", "Enter Full Screen", nullptr },
        { "help", "the Window menu", nullptr },
    };
    for (auto& anchor : anchors) {
        const dd::host::Command* command = dd::host::find_command(anchor.id);
        if (command && command->available_in(dd::host::App::mac)) {
            anchor.menu = dd::host::command_menu_of(anchor.id);
        }
    }
    auto reach = [&](std::string_view id) {
        for (auto& anchor : anchors) {
            if (anchor.id == id) {
                anchor.reached = true;
            }
        }
    };
    auto menu_of = [&](std::string_view id) {
        return std::ranges::find(anchors, id, &Anchor::id)
            ->menu; // every id asked for is among them
    };
    const dd::host::CommandMenu* edit_menu = menu_of("undo");
    const dd::host::CommandMenu* view_menu = menu_of("zoom-in");
    const dd::host::CommandMenu* help_menu = menu_of("help");
    bool window_menu = false;
    for (const auto& m : dd::host::command_menus()) {
        if (&m == help_menu) {
            add_window_menu(bar);
            window_menu = true;
        }
        NSMenu* menu = submenu(bar, ns(m.title));
        for (const auto& group : m.groups) {
            separate(menu);
            for (const auto& command : group.commands) {
                if (!command.available_in(dd::host::App::mac)) {
                    continue;
                }
                if (command.id == "about") {
                    continue; // in the DiaDraw menu
                }
                if (command.id == "save") {
                    [menu addItem:item(@"Close", @selector(performClose:), @"w")];
                }
                add_command(menu, command);
                reach(command.id);
                if (command.id == "save-as") {
                    [menu addItem:item(@"Revert To…", @selector(revertDocumentToSaved:), @"")];
                }
                if (command.id == "redo") {
                    [menu addItem:NSMenuItem.separatorItem];
                    [menu addItem:item(@"Cut", @selector(cut:), @"x")];
                    [menu addItem:item(@"Copy", @selector(copy:), @"c")];
                    [menu addItem:item(@"Paste", @selector(paste:), @"v")];
                    [menu addItem:item(@"Delete", @selector(delete:), @"")];
                    [menu addItem:item(@"Select All", @selector(selectAll:), @"a")];
                }
            }
        }
        if (menu.itemArray.lastObject.isSeparatorItem) {
            [menu removeItem:menu.itemArray.lastObject];
        }
        if (&m == edit_menu) {
            separate(menu);
            [menu addItem:item(@"Find…", @selector(performFindPanelAction:), @"f")];
        }
        if (&m == view_menu) {
            separate(menu);
            [menu addItem:item(@"Enter Full Screen", @selector(toggleFullScreen:), @"f",
                              NSEventModifierFlagCommand | NSEventModifierFlagControl)];
        }
        if (&m == help_menu) {
            NSApp.helpMenu = menu;
        }
    }
    if (!window_menu) {
        add_window_menu(bar);
    }
    for (const auto& anchor : anchors) {
        if (!anchor.menu || !anchor.reached) {
            missing_commands().push_back(
                "no command " + std::string(anchor.id) + " to place " + anchor.what + " by");
        }
    }
    return bar;
}

} // namespace

@implementation DDAppDelegate

/// DiaDraw › About DiaDraw: the standard panel (name, version and copyright from the bundle) with
/// the licence and the open-source software the app ships, each linked, as its credits.
- (void)showAbout:(id)sender
{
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
        [out appendAttributedString:[[NSAttributedString alloc] initWithString:s
                                                                    attributes:attributes]];
    };
    auto link = [&](NSMutableAttributedString* out, NSString* s, NSString* url) {
        NSMutableDictionary* attributes = [body mutableCopy];
        if (NSURL* u = [NSURL URLWithString:url]) {
            attributes[NSLinkAttributeName] = u;
        }
        append(out, s, attributes);
    };
    NSMutableAttributedString* credits = [[NSMutableAttributedString alloc] init];
    append(credits, [ns(dd::host::kSummary) stringByAppendingString:@"\nFree software under the "],
        body);
    link(credits, ns(dd::host::kLicense), ns(dd::host::kLicenseUrl));
    append(credits, @".\n\n", body);
    append(credits, @"Open-source software\n", heading);
    for (const auto& credit : dd::host::credits_for("macos")) {
        link(credits, ns(credit.label()), ns(credit.url));
        append(credits, @"\n", body);
    }
    append(credits, @"\n", body);
    link(credits, @"Everything DiaDraw uses, and what for", ns(dd::host::kCreditsUrl));
    [NSApp orderFrontStandardAboutPanelWithOptions:@{ NSAboutPanelOptionCredits : credits }];
}

- (void)applicationWillFinishLaunching:(NSNotification*)note
{
    NSApp.mainMenu = build_menu();
}

- (void)applicationDidFinishLaunching:(NSNotification*)note
{
    // For tests: DIADRAW_SNAPSHOT=<file.png> writes the front window to a PNG and quits.
    const char* snapshot = getenv("DIADRAW_SNAPSHOT");
    // A normal launch comes to the front with its window key, so the first click or keystroke goes
    // to the diagram. Launch Services only does this for some launches (not for the binary run from
    // a terminal or an IDE, and not always for a window restored minimized). The documents open
    // during launch, so wait one turn of the run loop for their windows. Test runs stay in the
    // background.
    if (!snapshot && !getenv("DIADRAW_SCRIPT")) {
        dispatch_async(dispatch_get_main_queue(), ^{ [self bringToFront]; });
    }
    // DIADRAW_SCRIPT=<file> runs canvas gestures from the file and writes a log to <file>.log
    // first.
    if (const char* script = getenv("DIADRAW_SCRIPT")) {
        NSString* path = [NSString stringWithUTF8String:script];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1 * NSEC_PER_SEC)),
            dispatch_get_main_queue(), ^{
                DDDocument* doc
                    = NSDocumentController.sharedDocumentController.documents.firstObject;
                NSString* log =
                    [doc runScript:[NSString stringWithContentsOfFile:path
                                                             encoding:NSUTF8StringEncoding
                                                                error:nil]];
                // A command of the table (host/commands.hpp) with no action here fails every
                // gesture test.
                std::string missing;
                for (const std::string& line : missing_commands()) {
                    missing += line + "\n";
                }
                log = [ns(missing) stringByAppendingString:log ?: @""];
                [log writeToFile:[path stringByAppendingString:@".log"]
                      atomically:YES
                        encoding:NSUTF8StringEncoding
                           error:nil];
                if (!snapshot) {
                    [NSApp terminate:nil];
                }
            });
    }
    if (!snapshot) {
        return;
    }
    NSString* target = [NSString stringWithUTF8String:snapshot];
    dispatch_after(
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            NSWindow* window = NSApp.orderedWindows.firstObject;
            NSView* view = window.contentView;
            NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
            [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
            [[rep representationUsingType:NSBitmapImageFileTypePNG
                               properties:@ { }] writeToFile:target atomically:YES];
            [NSApp terminate:nil];
        });
}

- (void)bringToFront
{
    NSWindow* window = NSDocumentController.sharedDocumentController.currentDocument.windowForSheet;
    if (!window) {
        window = NSDocumentController.sharedDocumentController.documents.firstObject.windowForSheet;
    }
    if (window.miniaturized) {
        [window deminiaturize:nil];
    }
    [window makeKeyAndOrderFront:nil];
    if (@available(macOS 14.0, *)) {
        [NSApp activate];
    } else {
        [NSApp activateIgnoringOtherApps:YES];
    }
}

- (BOOL)applicationShouldOpenUntitledFile:(NSApplication*)sender
{
    return YES;
}

/// Opens the issue form for `kind` in the browser, with the app, version and macOS version filled
/// in.
- (void)openFeedback:(dd::host::FeedbackKind)kind
{
    NSOperatingSystemVersion v = NSProcessInfo.processInfo.operatingSystemVersion;
    std::string os
        = "macOS " + std::to_string(v.majorVersion) + "." + std::to_string(v.minorVersion);
    if (v.patchVersion) {
        os += "." + std::to_string(v.patchVersion);
    }
    [self openAddress:dd::host::feedback_url(kind, { "macOS", os })
                  why:@"Open this address to report it:"];
}

/// Help › DiaDraw in Nine Ideas, Tutorial, Language Reference, User Guide and Libraries: the page
/// on the website, in the browser.
- (IBAction)openHelpPage:(NSMenuItem*)sender
{
    if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= dd::host::kHelpPages.size()) {
        return;
    }
    [self openAddress:dd::host::kHelpPages[static_cast<std::size_t>(sender.tag)].url()
                  why:@"Open this address to read it:"];
}

/// Opens `address` in the browser. When no browser opens, shows it with `why` above it and a button
/// that copies it.
- (void)openAddress:(const std::string&)address why:(NSString*)why
{
    NSString* url = ns(address);
    NSURL* link = [NSURL URLWithString:url];
    if (link && [NSWorkspace.sharedWorkspace openURL:link]) {
        return;
    }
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
- (IBAction)showCanvasHelp:(id)sender
{
    if (!self.helpPanel) {
        constexpr CGFloat kWidth = 580, kKeys = 230; // the panel's width and the keys' column
        NSFont* font = [NSFont systemFontOfSize:NSFont.systemFontSize];
        NSMutableParagraphStyle* rows = [[NSMutableParagraphStyle alloc] init];
        rows.tabStops = @[ [[NSTextTab alloc] initWithTextAlignment:NSTextAlignmentLeft
                                                           location:kKeys
                                                            options:@{ }] ];
        rows.headIndent = kKeys; // what a line does wraps under itself, not under the keys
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
            [out appendAttributedString:[[NSAttributedString alloc] initWithString:s
                                                                        attributes:attributes]];
        };
        NSMutableAttributedString* body = [[NSMutableAttributedString alloc] init];
        for (const auto& section : dd::host::canvas_help(dd::host::HelpKeys::mac)) {
            append(body, [ns(section.title) stringByAppendingString:@"\n"], heading);
            for (const auto& entry : section.entries) {
                append(body, ns(entry.keys), keys);
                append(body,
                    [@"\t"
                        stringByAppendingString:[ns(entry.action) stringByAppendingString:@"\n"]],
                    action);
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
        CGFloat used = NSHeight([view.layoutManager usedRectForTextContainer:view.textContainer])
            + 2 * view.textContainerInset.height;
        CGFloat height = std::min<CGFloat>(std::ceil(used), 640);
        scroll.frame = NSMakeRect(0, 0, kWidth, height);
        NSPanel* panel =
            [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, kWidth, height)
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

- (IBAction)reportBug:(id)sender
{
    [self openFeedback:dd::host::FeedbackKind::Bug];
}

- (IBAction)sendFeedback:(id)sender
{
    [self openFeedback:dd::host::FeedbackKind::Feedback];
}

/// File › Examples: the example opens as a new, untitled document.
- (IBAction)openExample:(NSMenuItem*)sender
{
    const auto examples = dd::host::examples();
    if (sender.tag < 0 || static_cast<std::size_t>(sender.tag) >= examples.size()) {
        return;
    }
    const dd::host::Example& example = examples[static_cast<std::size_t>(sender.tag)];
    [self openUntitledWithText:[[NSString alloc] initWithBytes:example.source.data()
                                                        length:example.source.size()
                                                      encoding:NSUTF8StringEncoding]
                        report:nil];
}

/// A new, untitled document showing `text`, with an import report in its status line if any.
- (void)openUntitledWithText:(NSString*)text report:(NSString*)report
{
    NSError* error = nil;
    DDDocument* doc = [NSDocumentController.sharedDocumentController
        makeUntitledDocumentOfType:@"com.diadraw.draw"
                             error:&error];
    if (!doc) {
        return;
    }
    doc.initialText = text;
    if (report) {
        doc.importReport = report;
    }
    [NSDocumentController.sharedDocumentController addDocument:doc];
    [doc makeWindowControllers];
    [doc showWindows];
}

- (IBAction)importDiagram:(id)sender
{
    [self importKeepingDrawioProperties:YES];
}

/// Import, leaving out the drawio.* properties other than drawio.id.
- (IBAction)importDiagramWithoutDrawioProperties:(id)sender
{
    [self importKeepingDrawioProperties:NO];
}

- (void)importKeepingDrawioProperties:(BOOL)keep
{
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.message = @"Import a Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN file";
    if ([panel runModal] != NSModalResponseOK) {
        return;
    }
    auto result = dd::host::import_file(panel.URL.path.UTF8String, keep);
    if (!result) {
        NSAlert* alert = [[NSAlert alloc] init];
        alert.messageText = [NSString stringWithUTF8String:result.error().message.c_str()];
        [alert runModal];
        return;
    }
    [self openUntitledWithText:[NSString stringWithUTF8String:result->text.c_str()]
                        report:result->report.empty()
            ? nil
            : [NSString stringWithUTF8String:result->report.c_str()]];
}

@end

int main(int argc, const char* argv[])
{
    @autoreleasepool {
        NSApplication* app = NSApplication.sharedApplication;
        // Test runs (a script or a snapshot) happen while someone may be typing in another app: run
        // in the background, never take focus, and ignore real keyboard and mouse input. Scripts
        // post their events straight to the views, so they are not affected.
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
                                                      case NSEventTypeMagnify:
                                                          return nil;
                                                      default:
                                                          return event;
                                                      }
                                                  }];
        }
        DDAppDelegate* delegate = [[DDAppDelegate alloc] init];
        app.delegate = delegate;
        if (!getenv("DIADRAW_SCRIPT") && !getenv("DIADRAW_SNAPSHOT")) {
            [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        }
        return NSApplicationMain(argc, argv);
    }
}
