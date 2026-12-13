#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>
#include "EngineCore.h"

const NSString* kConnectionName = @"HybridBopomofo_1_Connection";
IMKServer* server;
IMKCandidates* sharedCandidates;

NSPanel* phoneticHintPanel;
NSTextField* phoneticHintLabel;


NSPanel* customCandidatePanel = nil;
NSTextField* customCandidateLabel = nil;
NSInteger customCandidateIndex = 0;

void setupCustomCandidatePanel() {
    NSRect frame = NSMakeRect(0, 0, 180, 120);
    customCandidatePanel = [[NSPanel alloc] initWithContentRect:frame
                                                      styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                                        backing:NSBackingStoreBuffered
                                                          defer:NO];
    [customCandidatePanel setLevel:NSFloatingWindowLevel + 2];
    [customCandidatePanel setOpaque:NO];
    [customCandidatePanel setBackgroundColor:[NSColor colorWithWhite:0.12 alpha:0.95]];
    [customCandidatePanel setHasShadow:YES];
    [customCandidatePanel setIgnoresMouseEvents:NO];

    NSView* content = [customCandidatePanel contentView];
    [content setWantsLayer:YES];
    content.layer.cornerRadius = 8.0;

    customCandidateLabel = [[NSTextField alloc] initWithFrame:NSMakeRect(12, 8, 156, 104)];
    [customCandidateLabel setBezeled:NO];
    [customCandidateLabel setDrawsBackground:NO];
    [customCandidateLabel setEditable:NO];
    [customCandidateLabel setSelectable:NO];
    [customCandidateLabel setUsesSingleLineMode:NO];
    [customCandidateLabel setLineBreakMode:NSLineBreakByWordWrapping];
    [content addSubview:customCandidateLabel];
}

void hideCustomCandidatePanel() {
    [customCandidatePanel orderOut:nil];
}

CGFloat loadHintFontSize();
void showCustomCandidatePanel(id client, const std::vector<CandidateItem>& cands) {
    if (!customCandidatePanel) setupCustomCandidatePanel();
    if (cands.empty()) {
        hideCustomCandidatePanel();
        return;
    }

    if (customCandidateIndex < 0) customCandidateIndex = 0;
    if (customCandidateIndex >= (NSInteger)cands.size()) customCandidateIndex = cands.size() - 1;

    const NSInteger maxShow = 9;
    NSInteger pageStart = (customCandidateIndex / maxShow) * maxShow;
    NSInteger pageEnd = MIN((NSInteger)cands.size(), pageStart + maxShow);

    CGFloat fontSize = loadHintFontSize();
    NSFont* font = [NSFont systemFontOfSize:fontSize weight:NSFontWeightMedium];
    NSMutableAttributedString* attrText = [[NSMutableAttributedString alloc] init];

    CGFloat maxWidth = 0;
    NSInteger lineCount = pageEnd - pageStart;
    for (NSInteger i = pageStart; i < pageEnd; ++i) {
        NSString* itemText = [NSString stringWithUTF8String:cands[i].text.c_str()];
        if (!itemText) itemText = @"";
        NSString* line = [NSString stringWithFormat:@"%ld. %@%@", (long)(i - pageStart + 1), itemText, (i < pageEnd - 1 ? @"\n" : @"")];
        NSDictionary* attrs = @{
            NSFontAttributeName: font,
            NSForegroundColorAttributeName: (i == customCandidateIndex) ? [NSColor yellowColor] : [NSColor whiteColor]
        };
        NSAttributedString* lineAttr = [[NSAttributedString alloc] initWithString:line attributes:attrs];
        [attrText appendAttributedString:lineAttr];
        NSSize sz = [lineAttr size];
        if (sz.width > maxWidth) maxWidth = sz.width;
    }

    CGFloat padX = 16.0;
    CGFloat padY = 10.0;
    CGFloat lineH = ceil(fontSize * 1.38);
    CGFloat winW = ceil(maxWidth + padX * 2.0 + 12.0);
    CGFloat winH = ceil(lineH * lineCount + padY * 2.0);

    [customCandidateLabel setAttributedStringValue:attrText];
    [customCandidateLabel setFrame:NSMakeRect(padX, padY, winW - padX * 2.0, winH - padY * 2.0)];

    NSRect caretRect = NSZeroRect;
    @try {
        caretRect = [client firstRectForCharacterRange:NSMakeRange(0, 0) actualRange:NULL];
    } @catch (NSException* e) {}

    NSRect screen = [[NSScreen mainScreen] visibleFrame];
    CGFloat x = caretRect.origin.x;
    CGFloat y = caretRect.origin.y - winH - 6.0;
    if (caretRect.origin.x <= 0 || caretRect.origin.y <= 0 ||
        x < NSMinX(screen) || x > NSMaxX(screen) - 40 ||
        y < NSMinY(screen) || y > NSMaxY(screen) - 40) {
        x = NSMidX(screen) - winW / 2.0;
        y = NSMidY(screen) - winH / 2.0;
    }
    NSLog(@"[HybridBopomofo] showCustomCandidatePanel count=%lu font=%.1f rect=(%.1f, %.1f, %.1f, %.1f)",
          (unsigned long)cands.size(), fontSize, x, y, winW, winH);
    [customCandidatePanel setFrame:NSMakeRect(x, y, winW, winH) display:YES];
    [customCandidatePanel orderFrontRegardless];
}

void setupPhoneticHintPanel() {
    NSRect frame = NSMakeRect(0, 0, 120, 28);
    phoneticHintPanel = [[NSPanel alloc] initWithContentRect:frame
                                                   styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    [phoneticHintPanel setLevel:NSFloatingWindowLevel + 1];
    [phoneticHintPanel setOpaque:NO];
    [phoneticHintPanel setBackgroundColor:[NSColor clearColor]];
    [phoneticHintPanel setHasShadow:YES];
    [phoneticHintPanel setIgnoresMouseEvents:YES];

    NSVisualEffectView* bgView = [[NSVisualEffectView alloc] initWithFrame:frame];
    [bgView setMaterial:NSVisualEffectMaterialHUDWindow];
    [bgView setState:NSVisualEffectStateActive];
    [bgView setWantsLayer:YES];
    [[bgView layer] setCornerRadius:6.0];
    [[phoneticHintPanel contentView] addSubview:bgView];

    phoneticHintLabel = [[NSTextField alloc] initWithFrame:NSMakeRect(8, 4, 104, 20)];
    [phoneticHintLabel setBezeled:NO];
    [phoneticHintLabel setDrawsBackground:NO];
    [phoneticHintLabel setEditable:NO];
    [phoneticHintLabel setSelectable:NO];
    [phoneticHintLabel setTextColor:[NSColor whiteColor]];
    [phoneticHintLabel setFont:[NSFont systemFontOfSize:14 weight:NSFontWeightMedium]];
    [phoneticHintLabel setAlignment:NSTextAlignmentCenter];
    [bgView addSubview:phoneticHintLabel];
}

CGFloat loadHintFontSize() {
    NSString* cfgPath = [NSHomeDirectory() stringByAppendingPathComponent:@".config/HybridBopomofo/ui_config.txt"];
    NSString* content = [NSString stringWithContentsOfFile:cfgPath encoding:NSUTF8StringEncoding error:nil];
    if (content) {
        CGFloat val = [content doubleValue];
        if (val >= 10.0 && val <= 72.0) return val;
    }
    return 14.0; // 預設字體大小
}

void updatePhoneticHint(id client, const std::string& hintUtf8) {
    if (hintUtf8.empty() || !client) {
        [phoneticHintPanel orderOut:nil];
        return;
    }
    NSString* hintStr = [NSString stringWithUTF8String:hintUtf8.c_str()];
    if (!hintStr || hintStr.length == 0) {
        [phoneticHintPanel orderOut:nil];
        return;
    }

    // 即時讀取設定檔字體大小並套用
    CGFloat fontSize = loadHintFontSize();
    NSFont* font = [NSFont systemFontOfSize:fontSize weight:NSFontWeightMedium];
    [phoneticHintLabel setFont:font];
    [phoneticHintLabel setStringValue:hintStr];

    NSSize textSize = [hintStr sizeWithAttributes:@{NSFontAttributeName: font}];
    CGFloat padX = fontSize * 0.9;
    CGFloat padY = fontSize * 0.45;
    CGFloat width = MAX(fontSize * 2.4, textSize.width + padX * 2.0);
    CGFloat height = textSize.height + padY * 2.0;

    CGFloat offsetX = 0.0;
    CGFloat offsetY = 0.0;
    NSString* cfgPath = [NSHomeDirectory() stringByAppendingPathComponent:@".config/HybridBopomofo/ui_config.txt"];
    NSString* cfgContent = [NSString stringWithContentsOfFile:cfgPath encoding:NSUTF8StringEncoding error:nil];
    if (cfgContent) {
        for (NSString* rawLine in [cfgContent componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
            NSString* line = [rawLine stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
            if ([line hasPrefix:@"offset_x="]) {
                offsetX = [[line substringFromIndex:9] doubleValue];
            } else if ([line hasPrefix:@"offset_y="]) {
                offsetY = [[line substringFromIndex:9] doubleValue];
            }
        }
    }

    NSRect lineRect = NSZeroRect;
    [client attributesForCharacterIndex:0 lineHeightRectangle:&lineRect];

    CGFloat x = lineRect.origin.x + 14.0;
    CGFloat y = lineRect.origin.y + lineRect.size.height + 10.0;
    if (lineRect.origin.x == 0 && lineRect.origin.y <= 10) {
        NSPoint mouseLoc = [NSEvent mouseLocation];
        x = mouseLoc.x + 14.0;
        y = mouseLoc.y + 18.0;
    }

    NSRect visible = [[NSScreen mainScreen] visibleFrame];
    if (x + width > NSMaxX(visible) - 8.0) {
        x = MAX(NSMinX(visible) + 8.0, lineRect.origin.x - width - 10.0);
    }
    if (x < NSMinX(visible) + 8.0) x = NSMinX(visible) + 8.0;
    if (y + height > NSMaxY(visible) - 8.0) {
        y = MAX(NSMinY(visible) + 8.0, lineRect.origin.y - height - 10.0);
    }
    if (y < NSMinY(visible) + 8.0) y = NSMinY(visible) + 8.0;

    [phoneticHintPanel setFrame:NSMakeRect(x, y, width, height) display:YES];
    NSView* bgView = [[phoneticHintPanel contentView] subviews].firstObject;
    [bgView setFrame:NSMakeRect(0, 0, width, height)];
    [[bgView layer] setCornerRadius:MAX(6.0, fontSize * 0.35)];
    [phoneticHintLabel setFrame:NSMakeRect(0, padY, width, textSize.height)];
    [phoneticHintPanel orderFront:nil];
}


void saveHintFontSize(CGFloat fontSize) {
    NSString* dirPath = [NSHomeDirectory() stringByAppendingPathComponent:@".config/HybridBopomofo"];
    [[NSFileManager defaultManager] createDirectoryAtPath:dirPath withIntermediateDirectories:YES attributes:nil error:nil];
    NSString* cfgPath = [dirPath stringByAppendingPathComponent:@"ui_config.txt"];
    NSString* content = [NSString stringWithFormat:@"%.0f\n", fontSize];
    [content writeToFile:cfgPath atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

@interface HybridPrefsController : NSObject {
    NSWindow* _window;
    NSSlider* _slider;
    NSTextField* _valueLabel;
    NSTextField* _previewLabel;
}
+ (instancetype)shared;
- (void)showWindow;
@end

@implementation HybridPrefsController

+ (instancetype)shared {
    static HybridPrefsController* instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        instance = [[HybridPrefsController alloc] init];
    });
    return instance;
}

- (void)showWindow {
    if (!_window) {
        NSRect frame = NSMakeRect(0, 0, 340, 200);
        _window = [[NSWindow alloc] initWithContentRect:frame
                                              styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
        [_window setTitle:@"混打注音設定"];
        [_window setReleasedWhenClosed:NO];
        [_window center];

        NSView* content = [_window contentView];

        NSTextField* title = [[NSTextField alloc] initWithFrame:NSMakeRect(20, 152, 220, 22)];
        [title setStringValue:@"注音提示框字體大小"];
        [title setBezeled:NO];
        [title setDrawsBackground:NO];
        [title setEditable:NO];
        [title setSelectable:NO];
        [title setFont:[NSFont systemFontOfSize:13 weight:NSFontWeightMedium]];
        [content addSubview:title];

        CGFloat currentSize = loadHintFontSize();

        _valueLabel = [[NSTextField alloc] initWithFrame:NSMakeRect(260, 152, 60, 22)];
        [_valueLabel setStringValue:[NSString stringWithFormat:@"%.0f pt", currentSize]];
        [_valueLabel setBezeled:NO];
        [_valueLabel setDrawsBackground:NO];
        [_valueLabel setEditable:NO];
        [_valueLabel setSelectable:NO];
        [_valueLabel setAlignment:NSTextAlignmentRight];
        [content addSubview:_valueLabel];

        _slider = [[NSSlider alloc] initWithFrame:NSMakeRect(20, 118, 300, 24)];
        [_slider setMinValue:10.0];
        [_slider setMaxValue:72.0];
        [_slider setDoubleValue:currentSize];
        [_slider setTarget:self];
        [_slider setAction:@selector(sliderChanged:)];
        [_slider setContinuous:YES];
        [content addSubview:_slider];

        _previewLabel = [[NSTextField alloc] initWithFrame:NSMakeRect(20, 24, 300, 76)];
        [_previewLabel setStringValue:@"ㄨㄛˇ"];
        [_previewLabel setBezeled:NO];
        [_previewLabel setDrawsBackground:YES];
        [_previewLabel setBackgroundColor:[NSColor colorWithWhite:0.15 alpha:0.9]];
        [_previewLabel setTextColor:[NSColor whiteColor]];
        [_previewLabel setAlignment:NSTextAlignmentCenter];
        [_previewLabel setEditable:NO];
        [_previewLabel setSelectable:NO];
        [_previewLabel setFont:[NSFont systemFontOfSize:currentSize weight:NSFontWeightMedium]];
        [content addSubview:_previewLabel];
    }

    CGFloat currentSize = loadHintFontSize();
    [_slider setDoubleValue:currentSize];
    [_valueLabel setStringValue:[NSString stringWithFormat:@"%.0f pt", currentSize]];
    [_previewLabel setFont:[NSFont systemFontOfSize:currentSize weight:NSFontWeightMedium]];

    NSLog(@"[HybridBopomofo] showWindow triggered, currentSize=%.0f", currentSize);
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [_window setLevel:NSStatusWindowLevel];
    [_window setHidesOnDeactivate:NO];
    [_window setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary];
    [_window setIgnoresMouseEvents:NO];
    [_slider setEnabled:YES];
    [NSApp activateIgnoringOtherApps:YES];
    [_window makeKeyAndOrderFront:nil];
    [_window orderFrontRegardless];
}

- (void)sliderChanged:(id)sender {
    CGFloat val = round([_slider doubleValue]);
    [_valueLabel setStringValue:[NSString stringWithFormat:@"%.0f pt", val]];
    [_previewLabel setFont:[NSFont systemFontOfSize:val weight:NSFontWeightMedium]];
    saveHintFontSize(val);
}

@end

@interface HybridInputController : IMKInputController {
    HybridBopomofoEngine* _engine;
}
@end

@implementation HybridInputController {
    BOOL _shiftPending;
}

- (NSUInteger)recognizedEvents:(id)sender {
    return NSEventMaskKeyDown | NSEventMaskFlagsChanged;
}

- (instancetype)initWithServer:(IMKServer*)server delegate:(id)delegate client:(id)inputClient {
    self = [super initWithServer:server delegate:delegate client:inputClient];
    if (self) {
        _engine = new HybridBopomofoEngine();
    }
    return self;
}

- (void)dealloc {
    delete _engine;
}

- (NSArray*)candidates:(id)sender {
    NSMutableArray* list = [NSMutableArray array];
    const auto& cands = _engine->getCandidates();
    CGFloat fontSize = loadHintFontSize();
    NSDictionary* attrs = @{
        NSFontAttributeName: [NSFont systemFontOfSize:fontSize weight:NSFontWeightMedium]
    };
    for (const auto& item : cands) {
        NSString* str = [NSString stringWithUTF8String:item.text.c_str()];
        if (str) {
            NSAttributedString* attrStr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
            [list addObject:attrStr];
        }
    }
    return list;
}

- (void)candidateSelected:(NSAttributedString*)candidateString {
    NSString* selectedText = [candidateString string];
    const auto& cands = _engine->getCandidates();
    for (size_t i = 0; i < cands.size(); ++i) {
        NSString* itemStr = [NSString stringWithUTF8String:cands[i].text.c_str()];
        if ([itemStr isEqualToString:selectedText]) {
            _engine->selectCandidate(i);
            break;
        }
    }
    [sharedCandidates hide];
    [self updateClient:[self client]];
}

- (void)candidateSelectionChanged:(NSAttributedString*)candidateString {
}

- (BOOL)handleEvent:(NSEvent*)event client:(id)sender {
    NSEventModifierFlags modFlags = event.modifierFlags;
    if (event.type == NSEventTypeFlagsChanged) {
        BOOL hasOtherMod = (modFlags & NSEventModifierFlagCommand) ||
                           (modFlags & NSEventModifierFlagControl) ||
                           (modFlags & NSEventModifierFlagOption);
        BOOL isShiftKey = (event.keyCode == 56 || event.keyCode == 60);
        if (hasOtherMod) {
            _shiftPending = NO;
            return NO;
        }
        if (isShiftKey) {
            if (modFlags & NSEventModifierFlagShift) {
                _shiftPending = YES;
            } else if (_shiftPending) {
                _shiftPending = NO;
                _engine->toggleEnglishMode();
                if (_engine->isEnglishMode()) {
                    std::string comp = _engine->getCompositionText();
                    if (!comp.empty()) {
                        std::string clean;
                        for (char c : comp) { if (c != '\x1e') clean += c; }
                        if (!clean.empty()) {
                            NSString* outStr = [NSString stringWithUTF8String:clean.c_str()];
                            [sender insertText:outStr replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
                        }
                        [sender setMarkedText:@"" selectionRange:NSMakeRange(0, 0) replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
                    }
                    if ([sharedCandidates isVisible]) [sharedCandidates hide];
                }
                return YES;
            }
        }
        return NO;
    }

    if (event.type != NSEventTypeKeyDown) return NO;
    _shiftPending = NO;

    // 純英文模式：直接放行按鍵給系統原生輸入（保留 Cmd/Ctrl/Opt 快捷鍵）
    if (_engine->isEnglishMode()) {
        return NO;
    }

    NSEventModifierFlags flags = event.modifierFlags;
    if ((flags & NSEventModifierFlagCommand) || (flags & NSEventModifierFlagControl) || (flags & NSEventModifierFlagOption)) {
        return NO;
    }

    unsigned short keyCode = event.keyCode;
    NSString* chars = event.characters;
    char ch = (chars.length > 0) ? [chars characterAtIndex:0] : 0;

    // 強制鎖定大千注音關鍵符號鍵的硬體 keyCode（避免受系統其他語言鍵盤佈局影響）
    if (!(flags & NSEventModifierFlagShift)) {
        if (keyCode == 41) ch = ';';      // ㄤ
        else if (keyCode == 44) ch = '/'; // ㄥ
        else if (keyCode == 27) ch = '-'; // ㄦ
        else if (keyCode == 24) ch = '=';
        else if (keyCode == 43) ch = ',';
        else if (keyCode == 47) ch = '.';
    } else {
        if (keyCode == 41) ch = ':';
        else if (keyCode == 44) ch = '?';
        else if (keyCode == 27) ch = '_';
        else if (keyCode == 24) ch = '+';
        else if (keyCode == 43) ch = '<';
        else if (keyCode == 47) ch = '>';
    }

    if (_engine->isCandidateWindowOpen() && [sharedCandidates isVisible]) {
        if (keyCode == 53) {
            [sharedCandidates hide];
            return YES;
        }
        [sharedCandidates interpretKeyEvents:@[event]];
        return YES;
    }

    bool is_backspace = (keyCode == 51);
    bool is_enter     = (keyCode == 36 || keyCode == 76);
    bool is_left      = (keyCode == 123);
    bool is_right     = (keyCode == 124);
    bool is_down      = (keyCode == 125);

    if (!is_backspace && !is_enter && !is_left && !is_right && !is_down) {
        if (ch < 32 || ch > 126) return NO;
    }

    bool handled = _engine->processKey(ch, is_backspace, is_enter, is_left, is_right, is_down);
    if (handled) {
        [self updateClient:sender];
        if (_engine->isCandidateWindowOpen()) {
            [sharedCandidates updateCandidates];
            [sharedCandidates show:kIMKLocateCandidatesBelowHint];
        } else {
            [sharedCandidates hide];
        }
    }
    return handled ? YES : NO;
}

- (void)updateClient:(id)sender {
    std::string committed = _engine->popCommittedText();
    if (!committed.empty()) {
        NSString* commitStr = [NSString stringWithUTF8String:committed.c_str()];
        [sender insertText:commitStr replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
    }

    updatePhoneticHint(sender, _engine->getPhoneticHintText());

    // 直接使用純淨組字字串，不再額外塞入 '│' 字元（避免與系統原生游標重疊成兩個游標）
    std::string rawComp = _engine->getRawCompositionText();
    if (rawComp.empty()) {
        [sender setMarkedText:@""
               selectionRange:NSMakeRange(0, 0)
             replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
        return;
    }

    NSString* displayStr = [NSString stringWithUTF8String:rawComp.c_str()];
    NSUInteger totalLen = displayStr.length;
    NSUInteger cursorPos = MIN((NSUInteger)_engine->getCursorCharOffset(), totalLen);

    NSMutableAttributedString* attrStr = [[NSMutableAttributedString alloc] initWithString:displayStr];

    // 全段先套用一般已轉換細底線
    NSDictionary* baseAttrs = [self markForStyle:kTSMHiliteConvertedText atRange:NSMakeRange(0, totalLen)];
    if (baseAttrs) {
        [attrStr addAttributes:baseAttrs range:NSMakeRange(0, totalLen)];
    }

    // 將當前游標所在的編輯目標字元標示為粗底線高亮 (kTSMHiliteSelectedRawText)，不增加額外游標符號
    if (totalLen > 0) {
        NSUInteger highlightIdx = (cursorPos > 0) ? (cursorPos - 1) : 0;
        if (highlightIdx < totalLen) {
            NSDictionary* activeAttrs = [self markForStyle:kTSMHiliteSelectedRawText atRange:NSMakeRange(highlightIdx, 1)];
            if (activeAttrs) {
                [attrStr addAttributes:activeAttrs range:NSMakeRange(highlightIdx, 1)];
            }
        }
    }

    [sender setMarkedText:attrStr
           selectionRange:NSMakeRange(cursorPos, 0)
         replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
}

- (void)deactivateServer:(id)sender {
    [sharedCandidates hide];
    [phoneticHintPanel orderOut:nil];
    [super deactivateServer:sender];
}


- (NSMenu*)menu {
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@"HybridBopomofo"];
    NSMenuItem* prefsItem = [[NSMenuItem alloc] initWithTitle:@"混打注音設定⋯"
                                                       action:@selector(showPreferences:)
                                                keyEquivalent:@""];
    [prefsItem setTarget:self];
    [menu addItem:prefsItem];
    return menu;
}

- (void)showPreferences:(id)sender {
    NSLog(@"[HybridBopomofo] showPreferences clicked");
    dispatch_async(dispatch_get_main_queue(), ^{
        [[HybridPrefsController shared] showWindow];
    });
}

@end

int main(int argc, const char * argv[]) {
    @autoreleasepool {
        NSString* identifier = [[NSBundle mainBundle] bundleIdentifier];
        server = [[IMKServer alloc] initWithName:(NSString*)kConnectionName bundleIdentifier:identifier];
        sharedCandidates = [[IMKCandidates alloc] initWithServer:server
                                                       panelType:kIMKSingleColumnScrollingCandidatePanel];
        setupPhoneticHintPanel();
        [[NSApplication sharedApplication] run];
    }
    return 0;
}
