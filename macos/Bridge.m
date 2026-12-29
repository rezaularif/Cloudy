#import "Drawing.h"
#import <Security/Security.h>
#import <ServiceManagement/ServiceManagement.h>

static CGFloat width=400;
static CloudCanvas *root;
static NSSearchField *search;
static NSPanel *guide;
static NSPanel *startupGuide;
static BOOL transitionPage, wasBusy, showingBusy, refreshFailed;
static NSInteger segmentAction,previousSegment;
static int iconState;
static NSString *baseTip,*buildTip;
static void updateMenu(void);
static void stopMonitoring(void);
static void showGuide(void);
static void closeGuide(void);
static void removeLayout(void);
static NSScrollView *viewport;
static NSStatusItem *item;
static NSPanel *panel;
static NSSize panelSize;
static CGFloat requestedScale=1;
static void dismissPanel(void);
static void placePanel(void);
static NSTextField *account, *accountName;
static NSSecureTextField *secret;
static BOOL editingSavedAccount;
static NSTimer *timer;
static NSURLSession *session;
static void takeResponse(void);
static NSData *reply, *activityData;
static NSInteger responseStatus;
static _Atomic NSUInteger generation;
static int page=-1;
#ifdef CLOUDY_TEST
static BOOL capturing=YES;
static NSString *keyService,*profileKey;
#else
static const BOOL capturing=NO;
static NSString *const profileKey=@"cloudy.profile.v1";
static NSString *const keyService=@"app.cloudy.workers.analytics";
#endif
static NSMutableArray<NSNumber *> *events;
static NSMutableArray<CloudButton *> *buttonPool;
static NSMutableArray<CloudSegments *> *segmentPool;

static void enqueue(int code) {
    [events addObject:@(code)];
    // Wake the native event pump after asynchronous responses and timers.
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
        location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil
        subtype:0 data1:0 data2:0] atStart:NO];
}
void cloudy_show(void);
#include "Updater.h"

@interface CloudPanel : NSPanel
@end
@implementation CloudPanel
- (BOOL)canBecomeKeyWindow {return YES;}
- (void)cancelOperation:(id)sender { (void)sender;dismissPanel(); }
@end

@interface CloudHost : NSObject <NSApplicationDelegate, NSURLSessionTaskDelegate, NSWindowDelegate, NSSearchFieldDelegate>
@end
@implementation CloudHost
- (void)windowDidResignKey:(NSNotification *)notification {
    if(notification.object!=panel)return;
    // Give a pending status-button action a chance to toggle the panel.
    __weak NSPanel *old=panel;
    dispatch_async(dispatch_get_main_queue(),^{
        if(old && old==panel && !panel.keyWindow)dismissPanel();
    });
}
- (void)applicationDidChangeScreenParameters:(NSNotification *)notification {
    if(panel.visible)enqueue(-3);
}
- (void)controlTextDidChange:(NSNotification *)notification {
    if (notification.object==search && ![events containsObject:@(-5)]) enqueue(-5);
}
- (void)showTokens:(id)sender {
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://dash.cloudflare.com/profile/api-tokens"]];
}
- (void)backToApp:(id)sender {closeGuide();cloudy_show(); enqueue(-3);}
- (void)openLoginItems:(id)sender {
    if(!capturing)[SMAppService openSystemSettingsLoginItems];
}
- (void)toggle:(id)sender {
    if (panel.visible) dismissPanel();
    else { enqueue(-3); }
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)flag {
    enqueue(-3); return NO;
}
- (void)tap:(NSControl *)sender {
    int code=(int)sender.tag;
    if ([sender isKindOfClass:CloudSegments.class]) {
        segmentAction=code;previousSegment=((CloudSegments *)sender).initialIndex;
        code+=(int)((NSSegmentedControl *)sender).selectedSegment;
    }
    if ([sender isKindOfClass:NSPopUpButton.class]) code+=(int)((NSPopUpButton *)sender).indexOfSelectedItem;
    enqueue(code);
}
- (void)URLSession:(NSURLSession *)s task:(NSURLSessionTask *)t willPerformHTTPRedirection:(NSHTTPURLResponse *)response
        newRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURLRequest *))handler {
    handler(nil);
}
@end
static CloudHost *host;

static void editMenu(void) {
    NSMenu *menu=[NSMenu new];
    NSMenuItem *edit=[menu addItemWithTitle:@"Edit" action:nil keyEquivalent:@""];
    NSMenu *commands=[[NSMenu alloc] initWithTitle:@"Edit"];
    [commands addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [commands addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [commands addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [commands addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    edit.submenu=commands;
    NSApp.mainMenu=menu;
}

static void createStatusItem(void) {
    item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    NSStatusBarButton *b=item.button;
    b.image=glyph(@"cloud");
    b.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
    b.imagePosition=NSImageLeading; b.target=host; b.action=@selector(toggle:);
    [b setAccessibilityLabel:@"Cloudy Workers monitor"];
}

void cloudy_start(void) { @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    host=[CloudHost new]; NSApp.delegate=host;
    events=[NSMutableArray new];
    editMenu();
    [NSApp finishLaunching];
#ifdef CLOUDY_TEST
    NSApp.appearance=[NSAppearance appearanceNamed:[NSProcessInfo.processInfo.arguments containsObject:@"--dark"] ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
#endif
    root=[[CloudCanvas alloc] initWithFrame:NSMakeRect(0,0,width,500)];
    root.strokes=[NSMutableArray arrayWithCapacity:70];root.readouts=[NSMutableArray new];
    if (!capturing)createStatusItem();
    NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.HTTPMaximumConnectionsPerHost=6;
    config.timeoutIntervalForRequest=20; config.timeoutIntervalForResource=35;
    config.URLCache=nil; config.HTTPCookieStorage=nil; config.URLCredentialStorage=nil;
    session=[NSURLSession sessionWithConfiguration:config delegate:host delegateQueue:nil];
    if (!capturing) dispatch_async(dispatch_get_main_queue(), ^{ startUpdates(); });
}}

int cloudy_visible(void) { return panel.visible; }

int cloudy_event(void) {
    while (YES) { @autoreleasepool {
        if (events.count) {
            int code=events.firstObject.intValue; [events removeObjectAtIndex:0];
            if(code==-2)takeResponse();
            return code;
        }
        NSEvent *event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:NSDate.distantFuture inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event.type==NSEventTypeKeyDown) {
            if ((event.modifierFlags & NSEventModifierFlagCommand) && [event.charactersIgnoringModifiers isEqual:@"q"]) return 1;
            if (event.keyCode==53 && panel.visible) { dismissPanel(); continue; }
        }
        if (event) [NSApp sendEvent:event];
        [NSApp updateWindows];
    }}
}

// A borderless panel avoids the system popover's large glass/blur surfaces.
// Releasing the window on close also returns its backing store to macOS.
static void dismissPanel(void) {
    if(!panel)return;
    panel.delegate=nil;
    [panel orderOut:nil];[panel makeFirstResponder:nil];
    root.layer.contents=nil;
    viewport.documentView=nil;viewport=nil;panel.contentView=nil;
    [panel close];panel=nil;wasBusy=NO;
    if(page!=0)removeLayout();
    [buttonPool removeAllObjects];[segmentPool removeAllObjects];
}
static void placePanel(void){
    NSWindow *bar=item.button.window;
    NSScreen *screen=bar.screen?:NSScreen.mainScreen;
    NSRect available=screen.visibleFrame;
    CGFloat center=bar?NSMidX(bar.frame):NSMaxX(available)-width/2;
    CGFloat w=panelSize.width;
    CGFloat x=MAX(NSMinX(available)+6,MIN(round(center-w/2),NSMaxX(available)-w-6));
    CGFloat top=bar && NSMinY(bar.frame)>NSMidY(available)?NSMinY(bar.frame):NSMaxY(available);
    top=MIN(NSMaxY(available),top)-6;
    NSRect frame=NSMakeRect(x,MAX(NSMinY(available)+6,top-panelSize.height),w,panelSize.height);
    if(!NSEqualRects(panel.frame,frame))[panel setFrame:frame display:YES];
}
void cloudy_show(void) { @autoreleasepool {
    if(capturing)return;
    if(panel.visible){placePanel();return;}
    closeGuide();
    panel=[[CloudPanel alloc] initWithContentRect:(NSRect){NSZeroPoint,panelSize}
        styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:YES];
    panel.releasedWhenClosed=NO;panel.delegate=host;panel.hidesOnDeactivate=NO;
    panel.title=@"Cloudy";panel.level=NSPopUpMenuWindowLevel;
    panel.animationBehavior=NSWindowAnimationBehaviorNone;
    panel.collectionBehavior=NSWindowCollectionBehaviorMoveToActiveSpace|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorTransient;
    panel.opaque=NO;panel.backgroundColor=NSColor.clearColor;panel.hasShadow=YES;
    viewport=[[NSScrollView alloc] initWithFrame:(NSRect){NSZeroPoint,panelSize}];
    viewport.drawsBackground=NO;viewport.borderType=NSNoBorder;
    viewport.scrollerStyle=NSScrollerStyleOverlay;viewport.hasVerticalScroller=YES;viewport.autohidesScrollers=YES;
    viewport.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    viewport.wantsLayer=YES;viewport.layer.cornerRadius=16*panelSize.width/width;viewport.layer.masksToBounds=YES;
    viewport.layer.cornerCurve=kCACornerCurveContinuous;
    viewport.documentView=root;panel.contentView=viewport;
    [viewport.contentView scrollToPoint:NSZeroPoint];
    placePanel();
    [panel makeKeyAndOrderFront:nil];
    // On a newly created panel AppKit selects the first editable field.
    // Keep Settings neutral without changing the tab order or either draft.
    if (page==0 && editingSavedAccount && (account.currentEditor || secret.currentEditor))
        [panel makeFirstResponder:nil];
    if(!NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion){
        CABasicAnimation *fade=[CABasicAnimation animationWithKeyPath:@"opacity"];
        fade.fromValue=@.45;fade.toValue=@1;fade.duration=.12;
        [viewport.layer addAnimation:fade forKey:@"appear"];
    }
}}
static void removeLayout(void) {
    if(!buttonPool)buttonPool=[NSMutableArray arrayWithCapacity:24];
    if(!segmentPool)segmentPool=[NSMutableArray arrayWithCapacity:4];
    for(NSView *v in root.subviews.copy) {
        if((page==0 && (v==secret || v==account || v==accountName)) || ((page==4 || page==6 || page==7 || page==5) && v==search)) continue;
        [v removeFromSuperview];
        if([v isMemberOfClass:CloudButton.class] && !((CloudButton *)v).overlayIcon && buttonPool.count<24)[buttonPool addObject:(CloudButton *)v];
        else if([v isKindOfClass:CloudSegments.class] && !((CloudSegments *)v).sliding && segmentPool.count<4)[segmentPool addObject:(CloudSegments *)v];
    }
    [root.strokes removeAllObjects];[root.readouts removeAllObjects];[root removeAllToolTips];
}
void cloudy_appearance(int theme) { @autoreleasepool {
    if(capturing)return;
    NSApp.appearance=theme==0?nil:[NSAppearance appearanceNamed:theme==2?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];
    [panel.contentView setNeedsDisplay:YES];[guide.contentView setNeedsDisplay:YES];
}}
static NSRect availableFrame(void) {
    NSScreen *screen=item.button.window.screen?:NSScreen.mainScreen;
    return capturing||!screen?NSMakeRect(0,0,1440,960):screen.visibleFrame;
}
static CGFloat scaleFor(NSRect area) {
    return MIN(requestedScale,MAX(1,NSWidth(area)-12)/width);
}
void cloudy_window_size(int percent) {
    width=400;
    requestedScale=(percent>=60 && percent<=140 && percent%20==0)?percent/100.0:1;
}
void cloudy_compact(int points) {
    if(points==240 || points==320){width=points;requestedScale=1;}
}
int cloudy_available(void) { @autoreleasepool {
    NSRect area=availableFrame();
    return (int)floor((NSHeight(area)-18)/scaleFor(area));
}}
void cloudy_begin(int h,int newPage) { @autoreleasepool {
    BOOL changed=page!=newPage;
    if(changed) [root.window makeFirstResponder:nil];
    transitionPage=changed && page>=0 && !capturing && panel.visible;
    if(changed){search=nil;[events removeObject:@(-5)];}
    page=newPage;removeLayout();
    NSRect area=availableFrame();
    CGFloat panelScale=scaleFor(area);
    NSSize size=NSMakeSize(floor(width*panelScale),ceil(h*panelScale));
    NSRect frame=(NSRect){NSZeroPoint,size}, bounds=NSMakeRect(0,0,width,h);
    if(!NSEqualRects(root.frame,frame))root.frame=frame;
    if(!NSEqualRects(root.bounds,bounds))root.bounds=bounds;
    panelSize=NSMakeSize(size.width,MIN(size.height,NSHeight(area)-18));
    if(panel.visible) {
        viewport.layer.cornerRadius=16*panelScale;
        placePanel();
    }
    if(changed)[viewport.contentView scrollToPoint:NSZeroPoint];
}}
static BOOL motion(void){return !capturing && !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;}
void cloudy_finish(void) { @autoreleasepool {
    root.needsDisplay=YES;
    if(transitionPage && motion()){
        CATransition *fade=[CATransition animation];fade.type=kCATransitionFade;fade.duration=.16;
        fade.timingFunction=[CAMediaTimingFunction functionWithControlPoints:.23 :1 :.32 :1];
        [root.window.contentView.layer addAnimation:fade forKey:@"page"];
    }
    if(transitionPage)[root.window recalculateKeyViewLoop];
    wasBusy=showingBusy;segmentAction=0;
}}
// The normal template tracks the menu bar appearance. During a build, a
// full-color tile and a high-contrast symbol stay legible on any wallpaper.
static NSImage *menuImage(int state) {
    if(!state || state>8 || state<0)return glyph(@"cloud");
    NSString *name=@[@"",@"clock",@"loader",@"check",@"warning",@"circle-check",@"xmark",@"code",@"chevron-right"][state];
    static const unsigned colors[]={0,0x75531d,0xe15a00,0x008756,0xcd3030,0x3262bc,0x605c65,0x7046bb,0x605c65};
    return [NSImage imageWithSize:NSMakeSize(27,18) flipped:YES drawingHandler:^BOOL(NSRect b){
        (void)b;
        artwork(NSMakeRect(0,0,18,18),1,NO);
        fill(NSMakeRect(11,2,16,16),8,NSColor.whiteColor);
        fill(NSMakeRect(11.9,2.9,14.2,14.2),7.1,rgb(colors[state]));
        drawIcon(name,NSMakeRect(13,4,12,12),5);
        return YES;
    }];
}
static void menuState(int state,NSString *hint) {
    if(iconState!=state) {
        iconState=state;
        item.button.image=menuImage(state);
    }
    buildTip=hint;updateMenu();
}
static void updateMenu(void) {
    if(!item)return;
    NSString *tip=buildTip.length?[NSString stringWithFormat:@"%@\n%@",baseTip?:@"Cloudy",buildTip]:baseTip;
    if(![item.button.toolTip isEqual:tip]){ item.button.toolTip=tip;[item.button setAccessibilityLabel:tip]; }
}
void cloudy_caption(const void *s,size_t n,const void *hint,size_t hn,int busy) { @autoreleasepool {
    NSString *title=string(s,n);baseTip=string(hint,hn);showingBusy=busy>0;refreshFailed=busy<0;
    if(item && ![item.button.title isEqual:title])item.button.title=title;
    updateMenu();
}}
static BOOL fitsEasily(const uint8_t *s,size_t n,int size,int w) {
    // Fast conservative upper bound for ASCII text; non-ASCII falls through to CoreText.
    double bound=0;
    for(size_t i=0;i<n;i++){
        uint8_t c=s[i];
        if(c>=128)return NO;
        bound+=(c<='9'||c==' '||c==':'||c=='/'||c=='-'||c=='.'||c==',')?0.68:(c>='a'&&c<='z')?0.78:1.05;
    }
    return bound*size<=w;
}
void cloudy_label(const void *s,size_t n,int x,int y,int w,int size,int style,int tint,int align) { @autoreleasepool {
    if(!n)return;
    NSString *text=string(s,n);if(!text.length)return;
    NSFont *font=typeface(size,style);
    NSRect r=NSMakeRect(x,y,w,ceil(size*1.38)+1);
    NSDictionary *attr=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink(tint),NSParagraphStyleAttributeName:paraStyle(align)};
    if(!fitsEasily((const uint8_t *)s,n,size,w) && [text sizeWithAttributes:attr].width>w)[root addToolTipRect:r owner:text userData:NULL];
    [root.strokes addObject:^(BOOL dark){(void)dark;[text drawInRect:r withAttributes:attr];}];
    NSAccessibilityElement *el=[NSAccessibilityElement accessibilityElementWithRole:NSAccessibilityStaticTextRole frame:NSZeroRect label:text parent:root];
    [el setAccessibilityFrameInParentSpace:r];[root.readouts addObject:el];
}}
void cloudy_shape(int x,int y,int w,int h,int radius,int tint) { @autoreleasepool {
    [root.strokes addObject:^(BOOL dark){(void)dark;fill(NSMakeRect(x,y,w,h),radius,ink(tint));}];
}}
void cloudy_art(int x,int y,int w,int h,int kind) { @autoreleasepool {
    [root.strokes addObject:^(BOOL dark){artwork(NSMakeRect(x,y,w,h),kind,dark);}];
}}
void cloudy_gauge(int y,int h,double used,double limit,int paid) { @autoreleasepool {
    [root.strokes addObject:^(BOOL dark){(void)dark;gauge(NSMakeRect(22,y,356,h),used,limit,paid);}];
}}
void cloudy_spark(const double *p,size_t n,int y,int tint) { @autoreleasepool {
    NSData *values=[NSData dataWithBytes:p length:n*sizeof(double)];
    [root.strokes addObject:^(BOOL dark){(void)dark;spark(NSMakeRect(222,y,52,22),values,tint);}];
}}
void cloudy_search(const void *ptr,size_t len,int y) { @autoreleasepool {
    if(!search){
        search=[[NSSearchField alloc] initWithFrame:NSMakeRect(22,y,356,29)];
        search.placeholderString=@"Search Workers";search.stringValue=string(ptr,len);
        search.delegate=host;
    }
    CGFloat inset=width<400?14:22;
    search.frame=NSMakeRect(inset,y,width-2*inset,29);
    if(!search.superview)[root addSubview:search];
}}
void cloudy_search_hint(const void *s,size_t n) { @autoreleasepool {
    search.placeholderString=string(s,n);
}}
static void target(NSControl *v,int code) {
    v.target=host;v.action=@selector(tap:);v.tag=code;v.enabled=code!=0;
    [root addSubview:v];
}
// Compile the two bundled Lottie layers once. The Nucleo paths are
// rendered by AppKit, while Core Animation handles the transform tracks.
static CAAnimationGroup *compileTrack(NSDictionary *layer, double fps, BOOL rotate) {
    double end=[layer[@"op"] doubleValue];
    if(end<=0 || fps<=0)return nil;
    NSMutableArray *tracks=[NSMutableArray new];
    NSDictionary *paths=@{@"s":@"transform.scale",@"o":@"opacity",@"r":@"transform.rotation.z"};
    for(NSString *key in (rotate?@[@"s",@"o",@"r"]:@[@"s",@"o"])){
        CAKeyframeAnimation *track=[CAKeyframeAnimation animationWithKeyPath:paths[key]];
        NSMutableArray *times=[NSMutableArray new],*values=[NSMutableArray new],*curves=[NSMutableArray new];
        for(NSDictionary *frame in layer[@"ks"][key][@"k"]){
            [times addObject:@([frame[@"t"] doubleValue]/end)];
            [values addObject:@([frame[@"s"][0] doubleValue]*([key isEqual:@"r"]?M_PI/180.:.01))];
            if(frame[@"o"] && frame[@"i"])
                [curves addObject:[CAMediaTimingFunction functionWithControlPoints:[frame[@"o"][@"x"][0] floatValue]
                    :[frame[@"o"][@"y"][0] floatValue] :[frame[@"i"][@"x"][0] floatValue] :[frame[@"i"][@"y"][0] floatValue]]];
        }
        track.values=values;track.keyTimes=times;track.duration=end/fps;
        if(curves.count+1==values.count)track.timingFunctions=curves;
        [tracks addObject:track];
    }
    CAAnimationGroup *animation=[CAAnimationGroup animation];animation.animations=tracks;animation.duration=end/fps;
    return animation;
}
static CAAnimationGroup *syncAnimation(BOOL arrows) {
    static CAAnimationGroup *check,*refresh;
    if(!check || !refresh){
        NSData *bytes=[NSData dataWithContentsOfFile:resource(@"Cloudy-Refresh.json")];
#ifdef CLOUDY_TEST
        if(!bytes.length)bytes=[NSData dataWithContentsOfFile:@"Design/Motion/Cloudy-Refresh.json"];
#endif
        if(!bytes.length)return nil;
        NSDictionary *file=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:nil];
        double fps=[file[@"fr"] doubleValue];
        for(NSDictionary *layer in file[@"layers"]){
            if([layer[@"nm"] isEqual:@"Synced"])check=compileTrack(layer,fps,NO);
            if([layer[@"nm"] isEqual:@"Refresh"])refresh=compileTrack(layer,fps,YES);
        }
    }
    return arrows?refresh:check;
}
static CALayer *refreshLayer(CloudButton *button,NSString *name,int tint) {
    CALayer *icon=[CALayer layer];
    icon.bounds=CGRectMake(0,0,18,18);
    icon.anchorPoint=CGPointMake(.5,.5);
    icon.position=CGPointMake(NSMidX(button.bounds),NSMidY(button.bounds));
    icon.contentsScale=button.window.backingScaleFactor?:NSScreen.mainScreen.backingScaleFactor;
    NSImage *image=tintedGlyph(name,18,tint);
    NSAppearance *app=button.window ? button.effectiveAppearance : NSApp.effectiveAppearance;
    [app performAsCurrentDrawingAppearance:^{
        icon.contents=(__bridge id)[image CGImageForProposedRect:NULL context:nil hints:nil];
    }];
    [button.layer addSublayer:icon];
    return icon;
}
static void animateRefresh(CloudButton *button) {
    if(showingBusy){
        button.enabled=NO;button.toolTip=@"Refreshing…";[button setAccessibilityLabel:button.toolTip];
    }
    if(!motion() || (!showingBusy && (!wasBusy || refreshFailed || responseStatus!=200)))return;
    // AppKit owns the backing layer's anchor. Rotate only a centered child,
    // leaving the button, its hit area and hover background stationary.
    button.wantsLayer=YES;
    CALayer *icon=refreshLayer(button,@"refresh",showingBusy?2:0);
    button.overlayIcon=YES;button.needsDisplay=YES;
    if(showingBusy) {
        CABasicAnimation *spin=[CABasicAnimation animationWithKeyPath:@"transform.rotation.z"];
        spin.fromValue=@0;spin.toValue=@(M_PI*2);spin.duration=.85;spin.repeatCount=HUGE_VALF;
        [icon addAnimation:spin forKey:@"refresh"];
    } else {
        CAAnimationGroup *pulse=syncAnimation(NO),*arrows=syncAnimation(YES);
        CALayer *check=refreshLayer(button,@"check",3);
        if(pulse && arrows){
            check.opacity=0;
            [check addAnimation:pulse forKey:@"check"];
            [icon addAnimation:arrows forKey:@"arrows"];
        } else icon.opacity=0;
        __weak CloudButton *weakButton=button;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)((pulse?pulse.duration:.8)*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
            [check removeFromSuperlayer];[icon removeFromSuperlayer];weakButton.overlayIcon=NO;weakButton.needsDisplay=YES;
        });
    }
}
static CloudButton *takeButton(NSRect frame) {
    CloudButton *b=buttonPool.lastObject;
    if(b){
        [buttonPool removeLastObject];
        b.frame=frame;b.title=@"";b.toolTip=nil;b.image=nil;b.contentTintColor=nil;b.imagePosition=NSNoImage;
        b.inlineIcon=nil;b.leadingIcon=NO;b.overlayIcon=NO;b.style=0;b.metricSelected=NO;b.metricMarker=NSZeroRect;
        b.keyEquivalent=@"";b.keyEquivalentModifierMask=0;b.hovered=NO;b.highlighted=NO;b.wantsLayer=NO;
        [b setAccessibilityLabel:nil];[b setAccessibilityHelp:nil];[b setAccessibilityValue:nil];
        b.needsDisplay=YES;
        return b;
    }
    b=[[CloudButton alloc] initWithFrame:frame];
    b.bordered=NO;
    return b;
}
void cloudy_symbol(const void *s,size_t n,const void *hint,size_t hn,int x,int y,int size,int tint,int code) { @autoreleasepool {
    NSString *text=string(hint,hn);
    NSString *name=string(s,n);
    if(!code) {
        [root.strokes addObject:^(BOOL dark){(void)dark;drawIcon(name,NSMakeRect(x+(28-size)*.5,y+(28-size)*.5,size,size),tint);}];return;
    }
    NSImage *symbol=tintedGlyph(name,size,tint);
    CloudButton *b=takeButton(NSMakeRect(x,y,28,28));
    b.image=symbol;b.imagePosition=NSImageOnly;b.contentTintColor=ink(tint);
    b.toolTip=text; [b setAccessibilityLabel:text];
    target(b,code);
    if([name isEqual:@"refresh"]){
        b.keyEquivalent=@"r";
        b.keyEquivalentModifierMask=NSEventModifierFlagCommand;
        b.toolTip=[text stringByAppendingString:@" (⌘R)\nChecking metrics doesn’t use your Workers request allowance."];
        animateRefresh(b);
    }
}}
void cloudy_link_button(const void *s,size_t n,const void *icon,size_t len,int x,int y,int w,int leading,int code) { @autoreleasepool {
    CloudButton *b=takeButton(NSMakeRect(x,y,w,28));
    b.style=3;b.title=string(s,n);b.inlineIcon=string(icon,len);b.leadingIcon=leading;
    if([b.inlineIcon isEqual:@"github"]) b.style=0;
    if([b.inlineIcon isEqual:@"unlink"]) b.style=4;
    CGFloat content=ceil([b.title sizeWithAttributes:@{NSFontAttributeName:typeface(12,1)}].width)+35;
    CGFloat fit=MIN(w,content+([b.inlineIcon isEqual:@"github"]?18:0));
    b.frame=NSMakeRect(leading?x:x+w-fit,y,fit,28);
    [b setAccessibilityLabel:b.title];target(b,code);
}}
void cloudy_button(const void *s,size_t n,int x,int y,int w,int h,int style,int code) { @autoreleasepool {
    CloudButton *b=takeButton(NSMakeRect(x,y,w,h));
    b.style=style;b.title=string(s,n);
    if (style==1 && code) b.keyEquivalent=@"\r";
    if (code==1) b.toolTip=@"Quit Cloudy (⌘Q)";
    if (code==116) {
        b.toolTip=@"Show or hide release notes for this version";
        [b setAccessibilityHelp:b.toolTip];
    }
    if (style==6 && code) {
        b.toolTip=updates.version.length ? [NSString stringWithFormat:@"Install %@ and restart Cloudy",updates.version]
                                         : @"Install the update and restart Cloudy";
        [b setAccessibilityHelp:b.toolTip];
    }
    if (style==5 && [b.title hasPrefix:@"View "]) b.toolTip=[b.title substringFromIndex:5];
    [b setAccessibilityLabel:b.title];
    target(b,code);
}}
void cloudy_metric_button(const void *p,size_t n,const void *help,size_t hn,int x,int y,int w,int code,int selected,int gutter) { @autoreleasepool {
    CloudButton *b=takeButton(NSMakeRect(x,y,w,63));
    b.style=5;b.title=string(p,n);
    b.toolTip=string(help,hn);
    CGFloat d=gutter>=10?6:4;
    b.metricMarker=NSMakeRect(ceil((gutter-d)/2),8,d,d);
    b.metricSelected=selected!=0;
    [b setAccessibilityLabel:b.title];[b setAccessibilityHelp:b.toolTip];
    [b setAccessibilityValue:selected?@"Chart selected":@""];
    target(b,code);
}}
void cloudy_segment(const void *s,size_t n,int x,int y,int w,int selected,int code) { @autoreleasepool {
    NSArray *labels=[string(s,n) componentsSeparatedByString:@"|"];
    NSRect frame=NSMakeRect(x,y,w,28);
    CloudSegments *v=segmentPool.lastObject;
    if(v){
        [segmentPool removeLastObject];
        v.frame=frame;v.sliding=NO;v.needsDisplay=YES;
    }else{
        v=[[CloudSegments alloc] initWithFrame:frame];
        v.trackingMode=NSSegmentSwitchTrackingSelectOne;
        v.segmentDistribution=NSSegmentDistributionFillEqually;
    }
    v.segmentCount=labels.count;
    for(NSUInteger i=0;i<labels.count;i++){
        [v setLabel:labels[i] forSegment:i];
        [v setWidth:(CGFloat)w/labels.count forSegment:i];
    }
    v.selectedSegment=selected;v.initialIndex=selected;
    target(v,code);
    if(segmentAction && code==segmentAction && selected!=previousSegment && motion()){
        [v slideFrom:previousSegment];
    }
}}
void cloudy_select(const void *s,size_t n,int x,int y,int w,int selected,int code) { @autoreleasepool {
    NSPopUpButton *v=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(x,y,w,26) pullsDown:NO];
    [v addItemsWithTitles:[string(s,n) componentsSeparatedByString:@"|"]];
    [v selectItemAtIndex:selected]; v.font=[NSFont systemFontOfSize:12];
    if(code==82){
        [v setAccessibilityLabel:@"Sort Workers by"];
        if(w<100){v.bordered=NO;v.controlSize=NSControlSizeSmall;v.font=typeface(11,1);}
    }
    if(code==85)[v setAccessibilityLabel:@"Appearance"];
    if(code==50)[v setAccessibilityLabel:@"Menu bar"];
    if(code==40)[v setAccessibilityLabel:@"Auto-refresh"];
    target(v,code);
}}
void cloudy_plot(const double *p,size_t n,int x,int y,int w,int h,int64_t start,int64_t step) { @autoreleasepool {
    CloudPlot *v=[[CloudPlot alloc] initWithFrame:NSMakeRect(x,y,w,h)];
    v.values=[NSData dataWithBytes:p length:n*sizeof(double)];v.start=start;v.step=step;v.hover=-1;
    [v setAccessibilityElement:YES];[v setAccessibilityRole:NSAccessibilityImageRole];
    [v setAccessibilityLabel:@"Requests over time, in UTC"];
    // Keep the gradient in the existing canvas bitmap. Redrawing it in a
    // scaled layer allocates large temporary surfaces on Retina displays.
    [root.strokes addObject:^(BOOL dark){(void)dark;if(!v.seriesView)[v paintSeries];}];
    [root addSubview:v];
}}

static void selectMetric(CloudPlot *chart,int kind){
    chart.metric=kind;
    [chart setAccessibilityLabel:@[@"Invocations",@"Error rate",@"Request duration P99",@"CPU time P99",@"Wall time P99",@"Startup time P99"][kind]];
}
void cloudy_plot_metric(int kind) { @autoreleasepool {
    CloudPlot *chart=(CloudPlot *)root.subviews.lastObject;
    if(![chart isKindOfClass:CloudPlot.class] || kind<0 || kind>5)return;
    selectMetric(chart,kind);
    CloudSeries *series=[[CloudSeries alloc] initWithFrame:chart.frame];
    series.clipsToBounds=YES;series.plot=chart;chart.seriesView=series;
    [root addSubview:series positioned:NSWindowBelow relativeTo:chart];
}}
int cloudy_switch_metric(int kind,int code,const double *p,size_t n) { @autoreleasepool {
    if(!panel.visible || kind<0 || kind>5 || n<2)return 0;
    CloudPlot *chart=nil;
    CloudButton *tile=nil;
    for(NSView *v in root.subviews){
        if([v isKindOfClass:CloudPlot.class])chart=(CloudPlot *)v;
        if([v isKindOfClass:CloudButton.class] && v.tag==code)tile=(CloudButton *)v;
    }
    if(!chart.seriesView || !tile.enabled || chart.values.length!=n*sizeof(double))return 0;
    for(NSView *v in root.subviews)if([v isKindOfClass:CloudButton.class]){
        CloudButton *b=(CloudButton *)v;
        if(b.metricSelected!=(b==tile)){
            b.metricSelected=b==tile;
            [b setAccessibilityValue:b.metricSelected?@"Chart selected":@""];
            b.needsDisplay=YES;
        }
    }
    selectMetric(chart,kind);
    chart.values=[NSData dataWithBytes:p length:n*sizeof(double)];
    if(motion()){
        CATransition *fade=[CATransition animation];fade.type=kCATransitionFade;fade.duration=.16;
        [chart.seriesView.layer addAnimation:fade forKey:@"metric"];
    }
    chart.seriesView.needsDisplay=YES;chart.needsDisplay=YES;
    return 1;
}}
static void configureField(NSTextField *v,NSString *placeholder,NSString *label) {
    v.placeholderString=placeholder;v.font=[NSFont systemFontOfSize:13];
    v.bordered=NO; v.drawsBackground=NO; v.focusRingType=NSFocusRingTypeExterior;
    v.cell.usesSingleLineMode=YES;v.cell.scrollable=YES;
    [v setAccessibilityLabel:label];
}
void cloudy_input(const void *s,size_t n,int y,int saved) { @autoreleasepool {
    editingSavedAccount=saved!=0;
    if (!account) {
        account=[NSTextField new];secret=[NSSecureTextField new];
        configureField(account,@"32-character account ID",@"Cloudflare account ID");
        configureField(secret,saved?@"Leave blank to use saved token":@"Paste a read-only token",@"Cloudflare API token");
        account.stringValue=string(s,n);
    }
    account.editable=!saved;account.selectable=YES;
    account.frame=NSMakeRect(57,y+10,307,21);secret.frame=NSMakeRect(57,y+81,307,21);
    if (!account.superview) { [root addSubview:account]; [root addSubview:secret]; }
    if(saved==2 && (account.currentEditor || secret.currentEditor)) [panel makeFirstResponder:nil];
    account.hidden=secret.hidden=saved==2;
    account.nextKeyView=secret;
}}
void cloudy_name_field(const void *s,size_t n,int y) { @autoreleasepool {
    if(!accountName){
        accountName=[NSTextField new];
        configureField(accountName,@"Optional name",@"Account name");
        accountName.stringValue=string(s,n);
    }
    accountName.frame=NSMakeRect(36,y+10,328,21);
    if(!accountName.superview)[root addSubview:accountName];
    accountName.nextKeyView=account;
}}
void cloudy_clear(void) { @autoreleasepool {
    secret.stringValue=@"";[secret removeFromSuperview]; [account removeFromSuperview];
    [accountName removeFromSuperview];accountName=nil;secret=nil;account=nil;
}}
#include "WorkerMetrics.h"
int64_t cloudy_read(int which, void *p,size_t n) { @autoreleasepool {
    if (which==5 || which==6) {
        static NSData *cached[2];
        int idx=which-5;
        if (!cached[idx]) {
            NSString *key=which==5?@"CFBundleShortVersionString":@"CloudyReleaseNote";
            NSString *value=[NSBundle.mainBundle objectForInfoDictionaryKey:key];
#ifdef CLOUDY_TEST
            if (!value) value=[NSDictionary dictionaryWithContentsOfFile:@"macos/Info.plist"][key];
#endif
            cached[idx]=[value dataUsingEncoding:NSUTF8StringEncoding] ?: NSData.data;
        }
        NSData *data=cached[idx];
        if (n && n==data.length) memcpy(p,data.bytes,n);
        return data.length;
    }
    NSData *data=which==0 ? [NSUserDefaults.standardUserDefaults dataForKey:profileKey] :
        which==1 ? [account.stringValue dataUsingEncoding:NSUTF8StringEncoding] :
        which==3 ? [search.stringValue dataUsingEncoding:NSUTF8StringEncoding] :
        which==7 ? [accountName.stringValue dataUsingEncoding:NSUTF8StringEncoding] :
        which==4 ? activityData :
        which==8 || which==9 ? metricResults[which-8] : reply;
    if (n && n==data.length) {
        memcpy(p,data.bytes,n);
        if (which==2) reply=nil;
        if (which==8 || which==9) metricResults[which-8]=nil;
    }
    return data.length;
}}
void cloudy_schedule(int seconds) { @autoreleasepool {
    [timer invalidate]; timer=nil;
    if (seconds>0) {
        timer=[NSTimer scheduledTimerWithTimeInterval:seconds repeats:YES block:^(NSTimer *t) { (void)t; enqueue(-1); }];
        timer.tolerance=MIN(10,seconds/10.0);
    }
}}
void cloudy_link(const void *url,size_t n) { @autoreleasepool {
    NSURL *dest=[NSURL URLWithString:string(url,n)];
    if (([dest.scheme isEqual:@"https"] && [dest.host isEqual:@"dash.cloudflare.com"]) ||
        [dest.absoluteString isEqual:@"https://github.com/rezaularif/Cloudy"])
        [NSWorkspace.sharedWorkspace openURL:dest];
}}

#include "Cloudflare.h"
#include "Activity.h"
#include "Guide.h"
#include "Startup.h"
#include "Settings.h"
#include "Accounts.h"
