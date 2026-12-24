#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "core.hpp"
#include "strings.hpp"
#include <algorithm>
using namespace flash;

@interface Panel : NSView <NSDraggingDestination>
@property(copy) void (^acceptFile)(NSURL *);
@property BOOL busy;
@end
@implementation Panel
- (BOOL)isFlipped {
    return YES;
}
- (NSArray *)files:(id<NSDraggingInfo>)sender {
    return [sender.draggingPasteboard
        readObjectsForClasses:@[ NSURL.class ]
                      options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    return !self.busy && [self files:sender].count == 1 ? NSDragOperationCopy : NSDragOperationNone;
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSArray *files = [self files:sender];
    if (self.busy || files.count != 1)
        return NO;
    self.acceptFile(files.firstObject);
    return YES;
}
@end

static NSTextField *caption(NSView *view, NSString *str, CGFloat x, CGFloat y, CGFloat w, CGFloat size,
                            BOOL bold) {
    NSTextField *t = [NSTextField labelWithString:str];
    t.font = [NSFont systemFontOfSize:size weight:bold ? NSFontWeightSemibold : NSFontWeightRegular];
    t.frame = NSMakeRect(x, y, w, size + 7);
    [view addSubview:t];
    return t;
}
static void section(NSView *view, NSString *str, CGFloat y, CGFloat x) {
    caption(view, str, 24, y, 104, 13, YES);
    NSBox *line = [[NSBox alloc] initWithFrame:NSMakeRect(x, y + 8, 456 - x, 1)];
    line.boxType = NSBoxSeparator;
    [view addSubview:line];
}
@interface Controller : NSObject <NSApplicationDelegate, NSWindowDelegate> {
    NSWindow *window;
    Panel *panel;
    NSPopUpButton *port, *baud;
    NSComboBox *address;
    NSButton *detect, *browse, *advanced, *erase, *verify, *flashButton, *logButton;
    NSTextField *details, *filename, *status;
    NSProgressIndicator *progress;
    NSView *options;
    NSScrollView *scroll;
    NSTextView *logView;
    NSURL *image;
    std::vector<Device> list;
    BOOL expanded, logging;
}
@end
@implementation Controller
- (NSButton *)button:(NSString *)title action:(SEL)action rect:(NSRect)frame {
    NSButton *button = [NSButton buttonWithTitle:title target:self action:action];
    button.frame = frame;
    [panel addSubview:button];
    return button;
}
- (void)menu {
    NSMenu *bar = [NSMenu new];
    NSMenu *app = [NSMenu new];
    [bar addItem:[NSMenuItem new]];
    bar.itemArray.firstObject.submenu = app;
    [app addItemWithTitle:@"About ESPFlash" action:@selector(about:) keyEquivalent:@""].target = self;
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:@"Hide ESPFlash" action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Quit ESPFlash" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    NSMenuItem *item = [NSMenuItem new];
    [bar addItem:item];
    item.submenu = edit;
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    NSApp.mainMenu = bar;
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    [self menu];
    NSRect area = NSMakeRect(0, 0, 480, 400);
    window = [[NSWindow alloc] initWithContentRect:area
                                         styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                   NSWindowStyleMaskMiniaturizable
                                           backing:NSBackingStoreBuffered
                                             defer:NO];
    window.title = @"ESPFlash";
    window.delegate = self;
    window.releasedWhenClosed = NO;
    panel = [[Panel alloc] initWithFrame:area];
    window.contentView = panel;
    [panel registerForDraggedTypes:@[ NSPasteboardTypeFileURL ]];
    __weak Controller *weakSelf = self;
    panel.acceptFile = ^(NSURL *file) {
      [weakSelf choose:file];
    };
    NSImageView *icon = [NSImageView imageViewWithImage:NSApp.applicationIconImage];
    icon.frame = NSMakeRect(19, 9, 42, 42);
    [panel addSubview:icon];
    caption(panel, @"ESPFlash", 66, 17, 115, 20, YES);
    caption(panel, @"v1.0", 165, 23, 68, 12, NO).textColor = NSColor.secondaryLabelColor;
    NSButton *about = [self button:@"About" action:@selector(about:) rect:NSMakeRect(383, 16, 77, 28)];
    about.bordered = NO;
    about.contentTintColor = NSColor.controlAccentColor;
    section(panel, @"Device", 61, 82);
    port = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(20, 83, 340, 30) pullsDown:NO];
    port.target = self;
    port.action = @selector(changed:);
    [panel addSubview:port];
    detect = [self button:@"Detect" action:@selector(start:) rect:NSMakeRect(362, 82, 99, 32)];
    details = caption(panel, @"No board detected", 25, 118, 430, 13, NO);
    details.frame = NSMakeRect(25, 118, 430, 38);
    details.maximumNumberOfLines = 2;
    details.lineBreakMode = NSLineBreakByWordWrapping;
    details.textColor = NSColor.secondaryLabelColor;
    details.selectable = YES;
    section(panel, @"Firmware", 163, 98);
    filename = [[NSTextField alloc] initWithFrame:NSMakeRect(24, 189, 332, 26)];
    filename.editable = NO;
    filename.selectable = YES;
    filename.bezeled = YES;
    filename.bezelStyle = NSTextFieldRoundedBezel;
    filename.placeholderString = @"Drop a .bin file here";
    filename.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [panel addSubview:filename];
    browse = [self button:@"Browse…" action:@selector(browse:) rect:NSMakeRect(362, 186, 99, 32)];
    advanced = [self button:@"Advanced" action:@selector(toggle:) rect:NSMakeRect(22, 227, 125, 24)];
    logButton = [self button:@"Show log" action:@selector(toggle:) rect:NSZeroRect];
    for (NSButton *b in @[ advanced, logButton ]) {
        b.bordered = NO;
        b.alignment = NSTextAlignmentLeft;
        b.contentTintColor = NSColor.controlAccentColor;
        b.imagePosition = NSImageLeading;
    }
    options = [[NSView alloc] initWithFrame:NSMakeRect(22, 256, 436, 95)];
    [panel addSubview:options];
    caption(options, @"Flash offset", 2, 72, 180, 12, NO);
    caption(options, @"Baud rate", 224, 72, 180, 12, NO);
    address = [[NSComboBox alloc] initWithFrame:NSMakeRect(1, 40, 199, 28)];
    [address addItemsWithObjectValues:@[ @"0x0", @"0x1000", @"0x8000", @"0x10000" ]];
    address.stringValue = @"0x0";
    [options addSubview:address];
    baud = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(219, 40, 217, 28) pullsDown:NO];
    [baud addItemsWithTitles:@[ @"115200", @"230400", @"460800", @"921600" ]];
    [options addSubview:baud];
    erase = [NSButton checkboxWithTitle:@"Erase flash before writing"
                                 target:self
                                 action:@selector(state)];
    verify = [NSButton checkboxWithTitle:@"Verify MD5" target:nil action:nil];
    verify.state = NSControlStateValueOn;
    erase.frame = NSMakeRect(1, 8, 215, 24);
    verify.frame = NSMakeRect(223, 8, 180, 24);
    [options addSubview:erase];
    [options addSubview:verify];
    status = caption(panel, @"", 24, 265, 430, 13, NO);
    status.maximumNumberOfLines = 2;
    status.lineBreakMode = NSLineBreakByWordWrapping;
    progress = [[NSProgressIndicator alloc] init];
    progress.indeterminate = NO;
    progress.minValue = 0;
    progress.maxValue = 100;
    [panel addSubview:progress];
    flashButton = [self button:@"Flash" action:@selector(start:) rect:NSZeroRect];
    flashButton.controlSize = NSControlSizeLarge;
    flashButton.bezelColor = NSColor.controlAccentColor;
    scroll = [[NSScrollView alloc] init];
    scroll.hasVerticalScroller = YES;
    scroll.borderType = NSBezelBorder;
    logView = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 408, 126)];
    logView.autoresizingMask = NSViewWidthSizable;
    logView.textContainer.widthTracksTextView = YES;
    logView.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    logView.editable = NO;
    scroll.documentView = logView;
    [panel addSubview:scroll];
    [self layout];
    [self changed:nil];
    [self refresh];
    [NSTimer scheduledTimerWithTimeInterval:1.6
                                    repeats:YES
                                      block:^(NSTimer *t) {
                                        [weakSelf refresh];
                                      }];
    [window center];
    [window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}
- (void)layout {
    CGFloat y = expanded ? 100 : 0;
    options.hidden = !expanded;
    scroll.hidden = !logging;
    advanced.image = [NSImage imageWithSystemSymbolName:expanded ? @"chevron.down" : @"chevron.right"
                               accessibilityDescription:nil];
    logButton.image = [NSImage imageWithSystemSymbolName:logging ? @"chevron.down" : @"chevron.right"
                                accessibilityDescription:nil];
    logButton.title = logging ? @"Hide log" : @"Show log";
    NSRect frame = window.frame;
    NSRect next = [window frameRectForContentRect:NSMakeRect(0, 0, 480, 395 + y + (logging ? 146 : 0))];
    next.origin = NSMakePoint(frame.origin.x, NSMaxY(frame) - next.size.height);
    [window setFrame:[window constrainFrameRect:next toScreen:window.screen] display:YES];
    status.frame = NSMakeRect(24, 267 + y, 432, 37);
    progress.frame = NSMakeRect(24, 309 + y, 432, 13);
    logButton.frame = NSMakeRect(22, 343 + y, 125, 24);
    flashButton.frame = NSMakeRect(294, 333 + y, 167, 44);
    scroll.frame = NSMakeRect(24, 390 + y, 432, 130);
}
- (void)toggle:(id)sender {
    if (sender == advanced)
        expanded = !expanded;
    else
        logging = !logging;
    [self layout];
}
- (void)state {
    BOOL available = !panel.busy && port.indexOfSelectedItem >= 0 &&
                     port.indexOfSelectedItem < (NSInteger)list.size();
    for (NSControl *control in @[ port, browse, erase, verify, address, baud ])
        control.enabled = !panel.busy;
    detect.enabled = available;
    flashButton.enabled = available && image != nil;
    flashButton.title = panel.busy ? @"Working…" : erase.state ? @"Erase & flash" : @"Flash";
}
- (void)changed:(id)sender {
    NSInteger i = port.indexOfSelectedItem;
    NSString *ids = (i >= 0 && i < (NSInteger)list.size()) ? ns(list[i].usb) : @"";
    details.stringValue = ids.length
                              ? [@"No board detected    ·    VID:PID  " stringByAppendingString:ids]
                              : @"No board detected";
    status.textColor = NSColor.labelColor;
    status.stringValue = list.empty() ? @"Connect a board with a USB data cable."
                         : i < 0      ? @"Select a serial port."
                         : image      ? @"Ready to flash"
                                      : @"Choose a .bin file or drop it here.";
    progress.doubleValue = 0;
    [self state];
}
- (void)refresh {
    if (panel.busy)
        return;
    auto next = devices();
    if (next == list && port.numberOfItems)
        return;
    NSInteger old = port.indexOfSelectedItem, selected = -1;
    [port removeAllItems];
    for (size_t i = 0; i < next.size(); ++i) {
        [port addItemWithTitle:ns(next[i].label)];
        if (old >= 0 && old < (NSInteger)list.size() && list[old] == next[i])
            selected = i;
    }
    bool preserved = selected >= 0;
    if (!preserved && list.empty() && next.size() == 1)
        selected = 0;
    list = std::move(next);
    if (list.empty())
        [port addItemWithTitle:@"No serial ports"];
    else
        [port selectItemAtIndex:selected];
    if (!preserved)
        [self changed:nil];
}
- (void)choose:(NSURL *)file {
    if (panel.busy)
        return;
    image = [file.pathExtension.lowercaseString isEqualToString:@"bin"] ? file : nil;
    filename.stringValue = image.lastPathComponent ?: @"";
    filename.toolTip = image.path;
    status.textColor = image ? NSColor.labelColor : NSColor.systemRedColor;
    status.stringValue = !image ? @"Choose a .bin firmware image."
                         : port.indexOfSelectedItem < 0 || list.empty() ? @"Select a serial port."
                                                                        : @"Ready to flash";
    progress.doubleValue = 0;
    [self state];
}
- (void)browse:(id)sender {
    NSOpenPanel *dialog = [NSOpenPanel openPanel];
    dialog.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"bin"] ?: UTTypeData ];
    [dialog beginSheetModalForWindow:window
                   completionHandler:^(NSModalResponse result) {
                     if (result == NSModalResponseOK)
                         [self choose:dialog.URL];
                   }];
}

- (void)receive:(Kind)kind message:(NSString *)message percent:(int)value {
    if (logView.string.length > 200000)
        logView.string = @"";
    [logView.textStorage
        appendAttributedString:[[NSAttributedString alloc]
                                   initWithString:[message stringByAppendingString:@"\n"]
                                       attributes:@{
                                           NSFontAttributeName :
                                               [NSFont monospacedSystemFontOfSize:11
                                                                           weight:NSFontWeightRegular],
                                           NSForegroundColorAttributeName : NSColor.textColor
                                       }]];
    [logView scrollRangeToVisible:NSMakeRange(logView.string.length, 0)];
    if (kind == Kind::info)
        details.stringValue = message;
    else if (kind != Kind::log) {
        status.stringValue = message;
        status.textColor = kind == Kind::error ? NSColor.systemRedColor : NSColor.labelColor;
        progress.doubleValue = value;
    }
}
- (void)start:(id)sender {
    NSInteger i = port.indexOfSelectedItem;
    if (panel.busy || i < 0 || i >= (NSInteger)list.size())
        return;
    Job job{list[i]};
    if (sender == flashButton) {
        if (!image)
            return;
        auto value = offset(toWide(address.stringValue));
        if (!value) {
            status.stringValue = @"Enter a 4 KiB-aligned offset such as 0x1000.";
            return;
        }
        job.address = *value;
        job.file = toWide(image.path);
        job.baud = (uint32_t)baud.titleOfSelectedItem.integerValue;
        job.erase = erase.state == NSControlStateValueOn;
        job.verify = verify.state == NSControlStateValueOn;
        if (job.erase) {
            NSAlert *alert = [NSAlert new];
            alert.alertStyle = NSAlertStyleWarning;
            alert.messageText = @"Erase the entire flash?";
            alert.informativeText =
                [NSString stringWithFormat:
                              @"All settings, firmware and data on %@ will be erased before writing %@.",
                              ns(job.device.name), image.lastPathComponent];
            [alert addButtonWithTitle:@"Cancel"];
            [alert addButtonWithTitle:@"Erase & Flash"];
            if ([alert runModal] != NSAlertSecondButtonReturn)
                return;
        }
    }
    panel.busy = YES;
    [self state];
    details.stringValue = @"Checking device…";
    progress.doubleValue = 0;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      @autoreleasepool {
          run(job, [self](Kind k, wstring msg, int percent) {
              NSString *line = ns(msg);
              Controller *target = self;
              dispatch_async(dispatch_get_main_queue(), ^{
                [target receive:k message:line percent:percent];
              });
          });
          dispatch_async(dispatch_get_main_queue(), ^{
            self->panel.busy = NO;
            if ([self->details.stringValue isEqualToString:@"Checking device…"])
                self->details.stringValue = @"No board detected";
            [self state];
          });
      }
    });
}
- (void)about:(id)sender {
    NSAlert *a = [NSAlert new];
    a.messageText = @"ESPFlash 1.0";
    a.informativeText = @"Copyright © 2026 Omar Ghazala\nMIT License  ·  Third-party notices";
    NSScrollView *view = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, 396, 230)];
    view.hasVerticalScroller = YES;
    view.borderType = NSBezelBorder;
    NSTextView *body = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 374, 226)];
    body.editable = NO;
    NSMutableString *text = [NSMutableString string];
    for (NSString *name in @[ @"THIRD_PARTY_NOTICES.md", @"LICENSE", @"Apache-2.0.txt" ]) {
        NSString *item = [NSString stringWithContentsOfFile:[NSBundle.mainBundle.resourcePath
                                                                stringByAppendingPathComponent:name]
                                                   encoding:NSUTF8StringEncoding
                                                      error:nil];
        if (item)
            [text appendFormat:@"%@\n\n", item];
    }
    body.string = text;
    body.font = [NSFont systemFontOfSize:12];
    view.documentView = body;
    a.accessoryView = view;
    [a addButtonWithTitle:@"Close"];
    [a runModal];
}
- (BOOL)windowShouldClose:(NSWindow *)sender {
    if (panel.busy)
        NSBeep();
    return !panel.busy;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {
    return YES;
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
    if (panel.busy) {
        NSBeep();
        return NSTerminateCancel;
    }
    return NSTerminateNow;
}
@end
int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) Controller *controller = [Controller new];
        app.delegate = controller;
        [app run];
    }
    return 0;
}
