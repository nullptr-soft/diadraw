// DDDocument's files: opening and saving in Google Drive and OneDrive, saving before closing,
// and exporting the view.

#import "DDDocument+Internal.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <objc/message.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "host/share.hpp"

namespace {

NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

} // namespace

@implementation DDDocument (Files)

- (IBAction)shareLink:(id)sender
{
    // Use the editor even when the last keystroke has not reached the session yet.
    NSData* source = [_textView.string dataUsingEncoding:NSUTF8StringEncoding];
    if (!source) {
        return [self flash:@"Could not read the diagram text." sticky:NO];
    }
    auto link = dd::host::share_link(source.length
            ? std::string_view(static_cast<const char*>(source.bytes), source.length)
            : std::string_view { });
    if (!link) {
        return [self flash:ns(link.error().message) sticky:NO];
    }
    NSString* url = ns(*link);
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = @"Share Link";
    alert.informativeText = ns(std::string(dd::host::kShareDetail));
    NSTextField* field = [NSTextField textFieldWithString:url];
    field.editable = NO;
    field.selectable = YES;
    field.lineBreakMode = NSLineBreakByTruncatingMiddle;
    field.frame = NSMakeRect(0, 0, 360, 24);
    alert.accessoryView = field;
    [alert addButtonWithTitle:@"Copy Link"];
    [alert addButtonWithTitle:@"Cancel"];
    [alert beginSheetModalForWindow:self.windowForSheet
                  completionHandler:^(NSModalResponse response) {
                      if (response == NSAlertFirstButtonReturn) {
                          NSPasteboard* clipboard = NSPasteboard.generalPasteboard;
                          [clipboard clearContents];
                          BOOL copied = [clipboard setString:url forType:NSPasteboardTypeString];
                          [self flash:copied ? @"Link copied" : @"Could not copy the link."
                               sticky:NO];
                      }
                  }];
}

// ── Google Drive and OneDrive ──

- (IBAction)showCloudStorage:(id)sender
{
    [self showCloud:std::nullopt message:nil];
}

- (void)showCloud:(std::optional<dd::host::cloud::Provider>)provider message:(NSString*)message
{
    if (!_cloudPanel) {
        _cloudPanel = [[DDCloudPanel alloc] initWithDelegate:self];
        _lastProvider = dd::host::cloud::Provider::GoogleDrive;
    }
    const auto chosen = provider ? *provider : _cloud ? _cloud->provider : _lastProvider;
    _lastProvider = chosen;
    [_cloudPanel showOn:self.windowForSheet provider:chosen message:message];
}

- (NSString*)displayName
{
    if (!_cloud) {
        return super.displayName;
    }
    return [NSString stringWithFormat:@"%@ (%@)", ns(dd::host::cloud::plain_name(_cloud->name)),
        ns(std::string(dd::host::cloud::label(_cloud->provider)))];
}

- (void)takeCloudPlace:(const dd::host::cloud::Place&)place text:(NSString*)text
{
    _cloud = place;
    _lastProvider = place.provider;
    if ([_textView.string isEqualToString:text]) {
        [self updateChangeCount:NSChangeCleared];
    }
    for (NSWindowController* controller in self.windowControllers) {
        [controller synchronizeWindowTitleWithDocumentName];
    }
}

/// Saves the text to the document's place in a cloud, in the background; `done` gets whether it
/// did.
- (void)saveToCloud:(std::function<void(bool)>)done
{
    namespace cloud = dd::host::cloud;
    NSString* text = [_textView.string copy] ?: @"";
    [self flash:[NSString stringWithFormat:@"Saving to %@…",
                    ns(std::string(cloud::label(_cloud->provider)))]
         sticky:NO];
    __weak DDDocument* weak = self;
    _cloudSaver.save(DDPostToMain, *_cloud, text.UTF8String ?: "",
        [weak, done](const cloud::SaveOutcome& outcome) {
            DDDocument* doc = weak;
            if (!doc) {
                return;
            }
            if (outcome.needs_sign_in) {
                // The sign-in ran out: sign in from the panel, then save again.
                [doc showCloud:outcome.place.provider message:ns(outcome.message)];
            } else {
                // Typing meanwhile, or a move to another place, keeps the document edited.
                if (outcome.ok && doc->_cloud && doc->_cloud->provider == outcome.place.provider
                    && doc->_cloud->id == outcome.place.id
                    && std::string(doc->_textView.string.UTF8String ?: "") == outcome.text) {
                    [doc updateChangeCount:NSChangeCleared];
                }
                [doc flash:ns(outcome.message) sticky:NO];
            }
            if (done) {
                done(outcome.ok);
            }
        });
}

- (IBAction)saveDocument:(id)sender
{
    if (!_cloud) {
        return [super saveDocument:sender];
    }
    [self saveToCloud:nullptr];
}

// A diagram from a cloud with unsaved changes: offer to save it there, not to a file.
- (void)canCloseDocumentWithDelegate:(id)delegate
                 shouldCloseSelector:(SEL)selector
                         contextInfo:(void*)context
{
    if (!_cloud || !self.isDocumentEdited) {
        return [super canCloseDocumentWithDelegate:delegate
                               shouldCloseSelector:selector
                                       contextInfo:context];
    }
    __weak DDDocument* weak = self;
    std::function<void(bool)> reply = [delegate, selector, context, weak](bool close) {
        DDDocument* doc = weak;
        if (doc && delegate && selector) {
            ((void (*)(id, SEL, NSDocument*, BOOL, void*))objc_msgSend)(
                delegate, selector, doc, close ? YES : NO, context);
        }
    };
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = [NSString stringWithFormat:@"Save changes to “%@” in %@?",
        ns(dd::host::cloud::plain_name(_cloud->name)),
        ns(std::string(dd::host::cloud::label(_cloud->provider)))];
    alert.informativeText = @"Your changes are lost if you don't save them.";
    [alert addButtonWithTitle:@"Save"];
    [alert addButtonWithTitle:@"Cancel"];
    [alert addButtonWithTitle:@"Don't Save"];
    [alert beginSheetModalForWindow:self.windowForSheet
                  completionHandler:^(NSModalResponse response) {
                      DDDocument* doc = weak;
                      if (!doc || response == NSAlertSecondButtonReturn) {
                          return reply(false);
                      }
                      if (response == NSAlertThirdButtonReturn) {
                          return reply(true);
                      }
                      [doc saveToCloud:reply];
                  }];
}

- (NSString*)cloudText
{
    return _textView.string ?: @"";
}

- (NSString*)cloudSuggestedName
{
    if (_cloud) {
        return ns(dd::host::cloud::plain_name(_cloud->name));
    }
    return self.fileURL ? self.fileURL.lastPathComponent.stringByDeletingPathExtension
                        : @"Untitled";
}

- (const dd::host::cloud::Place*)cloudEditing
{
    return _cloud ? &*_cloud : nullptr;
}

- (void)cloudOpened:(const dd::host::cloud::Place&)place text:(NSString*)text
{
    _lastProvider = place.provider;
    // An untouched new window takes the diagram; otherwise it opens in a window of its own, as Open
    // does.
    if (!self.fileURL && !_cloud && !self.isDocumentEdited) {
        [self loadText:text];
        [self takeCloudPlace:place text:text];
        return;
    }
    NSError* error = nil;
    DDDocument* doc = [NSDocumentController.sharedDocumentController
        makeUntitledDocumentOfType:@"com.diadraw.draw"
                             error:&error];
    if (!doc) {
        return;
    }
    doc.initialText = text;
    [NSDocumentController.sharedDocumentController addDocument:doc];
    [doc makeWindowControllers];
    [doc takeCloudPlace:place text:text];
    [doc showWindows];
}

- (void)cloudSaved:(const dd::host::cloud::Place&)place text:(NSString*)text
{
    [self takeCloudPlace:place text:text];
    [self flash:[NSString stringWithFormat:@"Saved %@ in %@", ns(place.name),
                    ns(std::string(dd::host::cloud::label(place.provider)))]
         sticky:NO];
}

- (void)cloudRenamed:(const dd::host::cloud::Place&)place
{
    if (!_cloud || _cloud->provider != place.provider || _cloud->id != place.id) {
        return;
    }
    _cloud->name = place.name;
    for (NSWindowController* controller in self.windowControllers) {
        [controller synchronizeWindowTitleWithDocumentName];
    }
}

- (void)cloudRemoved:(const dd::host::cloud::Place&)place
{
    if (!_cloud || _cloud->provider != place.provider || _cloud->id != place.id) {
        return;
    }
    // The text stays, unsaved: saving again asks where.
    _cloud.reset();
    [self updateChangeCount:NSChangeDone];
    for (NSWindowController* controller in self.windowControllers) {
        [controller synchronizeWindowTitleWithDocumentName];
    }
}

// ── Export ──

- (void)saveExport:(NSString*)extension data:(NSData*)data
{
    NSSavePanel* panel = [NSSavePanel savePanel];
    NSString* base = self.displayName.stringByDeletingPathExtension;
    panel.nameFieldStringValue = [base stringByAppendingPathExtension:extension];
    UTType* type = [UTType typeWithFilenameExtension:extension];
    if (type) {
        panel.allowedContentTypes = @[ type ];
    }
    [panel beginSheetModalForWindow:self.windowControllers.firstObject.window
                  completionHandler:^(NSModalResponse response) {
                      if (response == NSModalResponseOK) {
                          [data writeToURL:panel.URL atomically:YES];
                      }
                  }];
}

- (void)export:(NSString*)extension result:(const dd::Result<std::string>&)result
{
    if (!result) {
        return [self flash:ns(result.error().message) sticky:NO];
    }
    [self saveExport:extension data:[NSData dataWithBytes:result->data() length:result->size()]];
}

- (IBAction)exportSVG:(id)sender
{
    [self export:@"svg" result:_doc->svg()];
}
- (IBAction)exportPNG:(id)sender
{
    [self export:@"png" result:_doc->png()];
}
- (IBAction)exportPDF:(id)sender
{
    [self export:@"pdf" result:_doc->pdf()];
}
- (IBAction)exportDrawio:(id)sender
{
    [self export:@"drawio" result:_doc->drawio()];
}
- (IBAction)exportBPMN:(id)sender
{
    [self export:@"bpmn" result:_doc->bpmn()];
}

@end
