// Display the editor's page in a separate read-only window. Leave the editor alone until exit.
#import "DDDocument+Internal.h"
#import "DDDrawing.h"
#include "host/presentation.hpp"

@interface DDSlide : NSView
@property (nonatomic) std::shared_ptr<dd::host::Presentation> show;
@property (nonatomic, strong) DDCanvasView* canvas;
@end

@implementation DDSlide

- (BOOL)isFlipped
{
    return YES;
}

- (void)drawRect:(NSRect)dirty
{
    [NSColor.windowBackgroundColor setFill];
    NSRectFill(dirty);
    const auto& page = _show->page([_canvas core]);
    if (!page) {
        return;
    }
    const NSSize size = self.bounds.size;
    if (auto fit = dd::host::fit_page(page->width, page->height, size.width, size.height)) {
        auto ctx = NSGraphicsContext.currentContext.CGContext;
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx, fit->x, fit->y);
        CGContextScaleCTM(ctx, fit->scale, fit->scale);
        dd::mac::paint(ctx, *page);
        CGContextRestoreGState(ctx);
    }
}
@end

@interface DDPresentation : NSWindow
@property (nonatomic, copy) void (^step)(BOOL forward);
@end

@implementation DDPresentation
- (BOOL)canBecomeKeyWindow
{
    return YES;
}

- (void)endPresentation:(id)sender
{
    [NSApp stopModal];
}

- (void)previousView:(id)sender
{
    self.step(NO);
}

- (void)nextView:(id)sender
{
    self.step(YES);
}

- (void)sendEvent:(NSEvent*)event
{
    if (event.type == NSEventTypeKeyDown
        && !(event.modifierFlags
            & (NSEventModifierFlagCommand | NSEventModifierFlagOption | NSEventModifierFlagControl))
        && event.charactersIgnoringModifiers.length == 1) {
        switch ([event.charactersIgnoringModifiers characterAtIndex:0]) {
        case 0x1b:
            return [self endPresentation:nil];
        case NSRightArrowFunctionKey:
        case NSPageDownFunctionKey:
        case ' ':
            return [self nextView:nil];
        case NSLeftArrowFunctionKey:
        case NSPageUpFunctionKey:
            return [self previousView:nil];
        }
    }
    [super sendEvent:event];
}
@end

@implementation DDDocument (Presentation)
- (IBAction)presentDiagram:(id)sender
{
    [self syncPendingText];
    if (_doc->views().empty()) {
        return [self flash:@"There is no view to present" sticky:NO];
    }
    NSScreen* screen = self.windowForSheet.screen ?: NSScreen.mainScreen;
    DDPresentation* window = [[DDPresentation alloc] initWithContentRect:screen.frame
                                                               styleMask:NSWindowStyleMaskBorderless
                                                                 backing:NSBackingStoreBuffered
                                                                   defer:NO];
    window.releasedWhenClosed = NO;
    window.title = @"Presentation Mode";
    DDSlide* slide = [[DDSlide alloc] init];
    slide.canvas = _canvas;
    auto show = std::make_shared<dd::host::Presentation>(*_doc);
    slide.show = show;
    NSButton* previous = [NSButton buttonWithTitle:@"Previous"
                                            target:window
                                            action:@selector(previousView:)];
    NSButton* next = [NSButton buttonWithTitle:@"Next" target:window action:@selector(nextView:)];
    NSButton* exit = [NSButton buttonWithTitle:@"Exit"
                                        target:window
                                        action:@selector(endPresentation:)];
    NSTextField* name = [NSTextField labelWithString:@""];
    name.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [name setContentCompressionResistancePriority:NSLayoutPriorityDefaultLow
                                   forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView* bar = [NSStackView stackViewWithViews:@[ previous, name, next, exit ]];
    NSView* root = window.contentView;
    for (NSView* view in @[ slide, bar ]) {
        view.translatesAutoresizingMaskIntoConstraints = NO;
        [root addSubview:view];
    }
    [NSLayoutConstraint activateConstraints:@[
        [slide.topAnchor constraintEqualToAnchor:root.safeAreaLayoutGuide.topAnchor],
        [slide.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
        [slide.trailingAnchor constraintEqualToAnchor:root.trailingAnchor],
        [slide.bottomAnchor constraintEqualToAnchor:bar.topAnchor constant:-10],
        [bar.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],
        [bar.widthAnchor constraintLessThanOrEqualToAnchor:root.widthAnchor],
        [bar.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-10],
    ]];
    void (^update)(void) = ^{
        name.stringValue = show->page([self->_canvas core])
            ? [NSString stringWithUTF8String:show->caption().c_str()]
            : @"Cannot draw this view";
        previous.enabled = next.enabled = self->_doc->views().size() > 1;
        slide.needsDisplay = YES;
    };
    window.step = ^(BOOL forward) {
        if (show->step(*self->_doc, forward)) {
            update();
        }
    };
    update();
    auto options = NSApp.presentationOptions;
    NSApp.presentationOptions
        = NSApplicationPresentationHideDock | NSApplicationPresentationHideMenuBar;
    [NSApp runModalForWindow:window];
    [window orderOut:nil];
    NSApp.presentationOptions = options;
    if (show->finish(*_doc)) {
        [self refresh];
    }
    window.step = nil;
}
@end
