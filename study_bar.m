// Native AppKit controls, same window as the local scrcpy display.
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <SDL3/SDL.h>
#include "study_geometry.h"
#define RAIL STUDY_RAIL
// Android native font, checked against the active study device.
static int readingPct=155, lastPct=155;
int study_extra(void) {return readingPct;}
static NSArray *readingChoices(void) {return @[@100,@120,@135,@155,@175,@190];}
static NSString *prefFile(void) {
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Android Study/reading-percent"];
}
// Called only on open and on a user request. No shell, polling or background service.
// The launcher supplies the Android SDK path and an explicit emulator serial.
// Only target the expected AVD. The setting survives a guest reboot.
static BOOL busy=NO;
static NSString *storedScale=nil;

static NSString *fontHint=nil;
static NSString *studySerial(void) {
    for(NSString *arg in NSProcessInfo.processInfo.arguments){
        if(![arg hasPrefix:@"--serial=emulator-"])continue;
        NSString *serial=[arg substringFromIndex:9];
        NSString *port=[serial substringFromIndex:9];
        if(port.length==4 && [port rangeOfCharacterFromSet:NSCharacterSet.decimalDigitCharacterSet.invertedSet].location==NSNotFound)return serial;
    }
    return nil;
}
static NSString *fontCommand(NSString *serial,NSArray *args){
    if(!serial)return nil;
    NSString *exe=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Android/sdk/platform-tools/adb"];
    if(![NSProcessInfo.processInfo.environment[@"ADB"] isEqualToString:exe])return nil;
    NSTask *task=[[NSTask alloc]init];
    task.executableURL=[NSURL fileURLWithPath:exe];
    task.arguments=[@[@"-s",serial] arrayByAddingObjectsFromArray:args];
    NSPipe *pipe=[NSPipe pipe];
    task.standardOutput=pipe;task.standardError=[NSFileHandle fileHandleWithNullDevice];
    task.standardInput=[NSFileHandle fileHandleWithNullDevice];
    if(![task launchAndReturnError:nil])return nil;
    for(int i=0;i<150 && task.running;i++) [NSThread sleepForTimeInterval:.02];
    if(task.running){[task terminate];return nil;}
    if(task.terminationStatus!=0)return nil;
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];
    return [[[NSString alloc]initWithData:data encoding:NSUTF8StringEncoding] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
static NSString *readScale(NSString *serial){
    NSString *name=fontCommand(serial,@[@"emu",@"avd",@"name"]);
    if(![[name componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet].firstObject isEqualToString:@"medium_tablet_storage_test"])return nil;
    NSString *val=fontCommand(serial,@[@"shell",@"settings",@"get",@"system",@"font_scale"]);
    if([val isEqualToString:@"null"])return @"1.0";
    return (val.doubleValue>=.5 && val.doubleValue<=3)?val:nil;
}
static void studyFontRequest(NSString *target);
static NSArray<NSString *> *fontSteps(void) {
    return @[@"1.0",@"1.12",@"1.20",@"1.25",@"1.30",@"1.35",@"1.40"];
}

#define STUDY_ACTION (SDL_EVENT_USER+98)
@interface StudyKey : NSButton
@end
@implementation StudyKey
- (BOOL)acceptsFirstMouse:(NSEvent *)event {return YES;}
- (BOOL)acceptsFirstResponder {return NO;}
@end
@interface StudyRail : NSView
@property(nonatomic,strong) NSArray<StudyKey *> *items;
@property(nonatomic) BOOL portrait;
@property(nonatomic) BOOL compact;
@end
@implementation StudyRail
- (BOOL)isFlipped {return YES;}
- (BOOL)mouseDownCanMoveWindow {return NO;}
- (void)mouseDown:(NSEvent *)e {}
- (void)scrollWheel:(NSEvent *)e {}
- (void)pickScale:(NSMenuItem *)item {
    if([item.representedObject isKindOfClass:NSString.class])studyFontRequest(item.representedObject);
}
- (void)pickReading:(NSMenuItem *)item {
    if(![readingChoices() containsObject:item.representedObject])return;
    SDL_Event msg={0}; msg.type=STUDY_ACTION; msg.user.code=-[item.representedObject intValue];
    SDL_PushEvent(&msg);
}
- (NSMenu *)sizeMenu {
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"字号"];
    [menu addItemWithTitle:@"背诵与基础字号（安卓全局）" action:nil keyEquivalent:@""].enabled=NO;
    for(NSString *value in fontSteps()){
        NSString *desc=[NSString stringWithFormat:@"%.0f%%%@",value.doubleValue*100,
             value.doubleValue==1?@"   系统默认":(value.doubleValue==1.25?@"   推荐":(value.doubleValue>1.3?@"   可能截字":@""))];
        NSMenuItem *i=[menu addItemWithTitle:desc action:@selector(pickScale:) keyEquivalent:@""];
        i.target=self; i.representedObject=value;
        i.state=(storedScale && fabs(value.doubleValue-storedScale.doubleValue)<.001)?NSControlStateValueOn:NSControlStateValueOff;
    }
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"竖屏讲解与总结（额外放大）" action:nil keyEquivalent:@""].enabled=NO;
    for(NSNumber *n in readingChoices()){
        NSString *desc=n.intValue==100?@"关闭":[NSString stringWithFormat:@"%@%%%@",n,n.intValue==155?@"   推荐":@""];
        NSMenuItem *i=[menu addItemWithTitle:desc action:@selector(pickReading:) keyEquivalent:@""];
        i.target=self; i.representedObject=n;
        i.state=(n.intValue==readingPct)?NSControlStateValueOn:NSControlStateValueOff;
    }
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"⌥L 开关阅读放大    ⌥D 换档" action:nil keyEquivalent:@""].enabled=NO;
    return menu;
}
- (void)sendKey:(NSButton *)sender {
    if(sender.tag==SDLK_L && sender.window){
        if(busy)return;
        NSMenu *menu=[self sizeMenu];
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(-menu.size.width-3,NSMinY(sender.frame)) inView:self];
        return;
    }
    SDL_Event msg = {0};
    msg.type=STUDY_ACTION; msg.user.code=(int)sender.tag;
    SDL_PushEvent(&msg);
}
- (void)drawRect:(NSRect)r {
    [[NSColor windowBackgroundColor] setFill]; NSRectFill(self.bounds);
    [[NSColor separatorColor] setFill]; NSRectFill(NSMakeRect(0,0,0.5,self.bounds.size.height));
    for (NSNumber *idx in @[@1,@4,@6]) {
        NSRect rect=self.items[idx.intValue].frame;
        NSRectFill(NSMakeRect(floor((NSWidth(self.bounds)-32)/2),round(NSMaxY(rect)+3),32,.5));
    }
}
- (void)refresh {
    NSArray *titles=@[self.portrait?@"横屏":@"竖屏",@"字号",@"返回",@"主页",@"多任务",@"音量＋",@"音量－",@"截图",@"全屏",@"电源"];
    NSString *status=storedScale?[NSString stringWithFormat:@"%.0f%%",storedScale.doubleValue*100]:@"读取中";
    NSString *nativeTip=fontHint?:[NSString stringWithFormat:@"基础 %@ · 竖屏讲解与总结 ×%.2f · ⌥L 开关阅读放大 · ⌥D 换档",status,readingPct/100.0];
    NSArray *icons=@[self.portrait?@"rectangle.landscape.rotate":@"rectangle.portrait.rotate",
                     @"textformat.size.larger",@"chevron.backward",@"house",@"square.on.square",@"speaker.wave.3",@"speaker.wave.1",
                     @"camera",@"arrow.up.left.and.arrow.down.right",@"power"];
    NSArray *tips=@[self.portrait?@"切换到横屏  ⌥R":@"切换到竖屏  ⌥R",nativeTip,@"返回上一级  ⌥B",@"安卓桌面  ⌥H",
                   @"最近使用的应用  ⌥S",@"增大安卓音量  ⌥↑",@"减小安卓音量  ⌥↓",@"截图到安卓相册",
                   @"进入或退出全屏  ⌥F",@"安卓锁屏或唤醒  ⌥P"];
    for (NSUInteger i=0;i<self.items.count;i++){
        StudyKey *b=self.items[i];
        NSString *icon=icons[i];
        NSImage *image=[NSImage imageWithSystemSymbolName:icon accessibilityDescription:nil];
        if(!image)image=[NSImage imageWithSystemSymbolName:@"rotate.right" accessibilityDescription:nil];
        b.image=[image imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:16 weight:NSFontWeightMedium]];
        b.imagePosition=self.compact?NSImageOnly:NSImageAbove;
        b.title=self.compact?@"":titles[i]; b.toolTip=tips[i]; b.accessibilityLabel=titles[i];
        b.contentTintColor=(i==0)?NSColor.whiteColor:(i==1 && (readingPct>100))?[NSColor systemBlueColor]:NSColor.labelColor;
        if(i==1) {
            b.layer.backgroundColor=(readingPct>100)?[[NSColor systemBlueColor] colorWithAlphaComponent:0.13].CGColor:[NSColor clearColor].CGColor;
            b.accessibilityValue=nativeTip;
            b.enabled=!busy;
            if(!self.compact)b.title=busy?@"调整中":@"字号";
        }
    }
}
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self=[super initWithFrame:frame])) {
        self.wantsLayer=YES;
        self.autoresizingMask=NSViewMinXMargin|NSViewHeightSizable;
        const int keys[]={SDLK_R,SDLK_L,SDLK_B,SDLK_H,SDLK_S,SDLK_UP,SDLK_DOWN,0,SDLK_F,SDLK_P};
        NSMutableArray *buttons=[NSMutableArray array];
        for (int i=0;i<10;i++) {
            StudyKey *b=[[StudyKey alloc] initWithFrame:NSZeroRect];
            b.tag=keys[i]; b.target=self; b.action=@selector(sendKey:);
            b.bezelStyle=NSBezelStyleRegularSquare; b.bordered=NO;
            b.font=[NSFont systemFontOfSize:10.5 weight:NSFontWeightMedium];
            b.focusRingType=NSFocusRingTypeNone;
            if(i<2) {
                b.wantsLayer=YES; b.layer.cornerRadius=10;
                b.layer.backgroundColor=[NSColor colorWithSRGBRed:.085 green:.375 blue:.78 alpha:1].CGColor;
            }
            [self addSubview:b];[buttons addObject:b];
        }
        self.items=buttons;[self refresh];
    }
    return self;
}
- (void)layout {
    [super layout];
    CGFloat h=NSHeight(self.bounds);
    BOOL compact=(h<476);
    if (compact!=self.compact){self.compact=compact;[self refresh];}
    CGFloat step=MAX(1,MIN(54,floor((h-38)/10)));
    CGFloat top=9;
    for (int i=0;i<10;i++){
        NSButton *b=self.items[i];
        b.frame=NSMakeRect(floor((NSWidth(self.bounds)-44)/2),top,44,MAX(1,step-2));
        top+=step;
        if(i==1 || i==4 || i==6) top+=7;
    }
    self.needsDisplay=YES;
}
@end
static StudyRail *rail;
static void studyFontRequest(NSString *target) {
    if(busy || !rail)return;
    NSString *serial=studySerial();
    if(!serial)return;
    if(target && ![fontSteps() containsObject:target])return;
    busy=YES; fontHint=nil; [rail refresh];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
            NSString *val=readScale(serial);
            if(target && val && fabs(val.doubleValue-target.doubleValue)>.001){
                fontCommand(serial,@[@"shell",@"settings",@"put",@"system",@"font_scale",target]);
                val=readScale(serial);
            }
            dispatch_async(dispatch_get_main_queue(),^{
                busy=NO;
                BOOL ok=val && (!target || fabs(val.doubleValue-target.doubleValue)<.001);
                if(val)storedScale=val;
                fontHint=ok ? nil : @"未能确认字号，请稍后再试";
                [rail refresh]; rail.needsDisplay=YES;
                SDL_Log("Study native font %s %.2f",ok?"confirmed":"unconfirmed",val.doubleValue);
                fflush(stdout);
            });
        }
    });
}
void study_set_extra(int choice){
    if(choice==0)choice=readingPct==100?lastPct:100;
    if(choice==-1){
        NSArray *options=readingChoices();
        choice=[options[([options indexOfObject:@(readingPct)]+1)%options.count] intValue];
    }
    if(![readingChoices() containsObject:@(choice)])return;
    readingPct=choice;
    if(choice>100)lastPct=choice;
    if(studySerial() && ![[@(choice) stringValue] writeToFile:prefFile() atomically:YES encoding:NSUTF8StringEncoding error:nil])
        SDL_Log("Study reading preference could not be saved");
    [rail refresh]; rail.needsDisplay=YES;
}
void study_rail_orientation(bool portrait) {
    if (rail){rail.portrait=portrait;[rail refresh];}
}
void study_rail_place(int width){
    if(!rail || !rail.superview)return;
    NSRect view=rail.superview.bounds;
    NSRect target=NSMakeRect(NSWidth(view)-width,0,width,NSHeight(view));
    if(!NSEqualRects(rail.frame,target)){
        rail.frame=target;
        [rail setNeedsLayout:YES];
        [rail setNeedsDisplay:YES];
    }
}
static NSSize remembered[2];
static NSWindow *windowFor(SDL_Window *s) {
    return (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(s), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
}
void study_fit(SDL_Window *s, int width, int height, int first) {
    @autoreleasepool {
        NSWindow *win=windowFor(s);
        if(!win || !width || !height)return;
        BOOL portrait=width<height;
        NSView *view=win.contentView;
        if(!rail) {
            int saved=[NSString stringWithContentsOfFile:prefFile() encoding:NSUTF8StringEncoding error:nil].intValue;
            if([readingChoices() containsObject:@(saved)]){
                readingPct=saved;
                if(saved>100)lastPct=saved;
            }
            rail=[[StudyRail alloc] initWithFrame:NSMakeRect(NSWidth(view.bounds)-RAIL,0,RAIL,NSHeight(view.bounds))];
            [view addSubview:rail positioned:NSWindowAbove relativeTo:nil];
            win.contentMinSize=NSMakeSize(238,288);
            studyFontRequest(nil);
        }
        BOOL old=rail.portrait;
        rail.portrait=portrait;[rail refresh];
        if((win.styleMask & NSWindowStyleMaskFullScreen)||win.miniaturized)return;
        NSRect prev=win.frame;
        NSRect work=(win.screen?:NSScreen.mainScreen).visibleFrame;
        NSSize current=view.bounds.size;
        if(!first && old!=portrait && current.width>RAIL+100 && current.height>100) {
            CGFloat cw=current.width-NSWidth(rail.frame);
            if(fabs(cw/current.height-(old?.625:1.6))<.04) remembered[old]=NSMakeSize(cw,current.height);
        }
        CGFloat extra=NSHeight(prev)-current.height;
        CGFloat capH=NSHeight(work)-extra-24;
        CGFloat capW=NSWidth(work)-RAIL-24;
        CGFloat ar=(CGFloat)width/height;
        CGFloat targetW=(remembered[portrait].width>0)?remembered[portrait].width:
                        (portrait?MIN(capH,870)*ar:1024);
        CGFloat w=round(MIN(targetW, MIN(capW, capH*ar)));
        CGFloat h=round(w/ar);
        // A display-only reconnection can carry over the previous window's
        // dimensions once, without changing subsequent cold launches.
        CGFloat total=w+RAIL;
        if(first && !portrait && studySerial()){
            NSString *path=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Android Study/reconnect-size-v9.plist"];
            NSDictionary *hint=[NSDictionary dictionaryWithContentsOfFile:path];
            if(hint && [hint[@"parent"] intValue]==getppid() && [hint[@"serial"] isEqual:studySerial()] &&
                fabs([NSDate date].timeIntervalSince1970-[hint[@"time"] doubleValue])<45){
                NSInteger ww=[hint[@"width"] integerValue],hh=[hint[@"height"] integerValue];
                if(ww>=512 && ww<=NSWidth(work) && hh>=300 && hh<=NSHeight(work)-extra+1 &&
                    fabs(ww-hh*ar-RAIL)<45) {
                    total=ww;h=hh;w=ww-study_rail_width((int)ww,(int)hh,width,height);
                }
            }
        }
        NSRect next=[win frameRectForContentRect:NSMakeRect(0,0,total,h)];
        CGFloat mx=first?NSMidX(work):NSMidX(prev), my=first?NSMidY(work):NSMidY(prev);
        next.origin.x=round(MAX(NSMinX(work),MIN(mx-NSWidth(next)/2,NSMaxX(work)-NSWidth(next))));
        next.origin.y=round(MAX(NSMinY(work),MIN(my-NSHeight(next)/2,NSMaxY(work)-NSHeight(next))));
        win.contentAspectRatio=NSZeroSize;
        [win setFrame:next display:YES animate:NO];
        win.contentAspectRatio=NSMakeSize(total,h);
        study_rail_place(study_rail_width((int)NSWidth(view.bounds),(int)NSHeight(view.bounds),width,height));
        [rail setNeedsLayout:YES];
        SDL_Log("Study backing %.1fx, native viewport %.0fx%.0f",win.backingScaleFactor,(NSWidth(view.bounds)-NSWidth(rail.frame))*win.backingScaleFactor,NSHeight(view.bounds)*win.backingScaleFactor);
        SDL_Log("Study fit %dx%d in %.0fx%.0f rail=%.0f",width,height,NSWidth(view.bounds)-NSWidth(rail.frame),NSHeight(view.bounds),NSWidth(rail.frame));
        fflush(stdout);
    }
}
void study_detach(void) { [rail removeFromSuperview]; rail=nil; }
