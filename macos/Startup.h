// macOS owns this list. Opening the guide never registers a login item.
static SMAppServiceStatus startupStatus(void) {
    // Captures use fixtures and must not reflect the developer's login items.
    return capturing ? SMAppServiceStatusNotRegistered : SMAppService.mainAppService.status;
}

static void startupCheck(NSRect rect) {
    fill(rect,NSWidth(rect)/2,ink(3));
    drawIcon(@"check",NSInsetRect(rect,2,2),6);
}

// A single hit target keeps the muted state actionable and gives VoiceOver
// both the current setting and the action that opens System Settings.
@interface StartupRow : CloudButton
@property(nonatomic) SMAppServiceStatus loginStatus;
@property(nonatomic) BOOL statusReady;
@end
@implementation StartupRow
- (void)setLoginStatus:(SMAppServiceStatus)status {
    if(_statusReady && _loginStatus==status)return;
    _statusReady=YES;_loginStatus=status;
    BOOL on=status==SMAppServiceStatusEnabled;
    BOOL pending=status==SMAppServiceStatusRequiresApproval;
    self.title=on?@"Manage Login Items":pending?@"Review Login Items":@"Open at Login";
    self.toolTip=on?@"Cloudy is already added to Login Items.":pending?@"Allow Cloudy in System Settings.":@"Set up Cloudy to open when you log in.";
    NSString *state=on?@"on":pending?@"approval required":@"off";
    [self setAccessibilityLabel:[NSString stringWithFormat:@"Startup, %@. %@",state,self.title]];
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    BOOL on=self.loginStatus==SMAppServiceStatusEnabled;
    BOOL active=self.enabled && (self.highlighted || self.hovered);
    BOOL gray=!on && self.loginStatus!=SMAppServiceStatusRequiresApproval;
    if(active)fill(self.bounds,7,ink(7));
    NSDictionary *label=@{NSFontAttributeName:typeface(13,0),NSForegroundColorAttributeName:gray?NSColor.secondaryLabelColor:ink(0)};
    drawIcon(@"monitor",NSMakeRect(7,6,16,16),1);
    [@"Startup" drawAtPoint:NSMakePoint(33,6) withAttributes:label];
    if(on)startupCheck(NSMakeRect(40+ceil([@"Startup" sizeWithAttributes:label].width),6,16,16));
    int tint=gray && !active?1:2;
    NSDictionary *link=@{NSFontAttributeName:typeface(12,1),NSForegroundColorAttributeName:ink(tint)};
    CGFloat edge=NSWidth(self.bounds)-7;
    [self.title drawAtPoint:NSMakePoint(edge-19-ceil([self.title sizeWithAttributes:link].width),7) withAttributes:link];
    drawIcon(@"arrow-up-right",NSMakeRect(edge-14,7,14,14),tint);
}
@end

void cloudy_startup_row(int y,int action) { @autoreleasepool {
    NSRect frame=NSMakeRect(15,y,370,28);
    StartupRow *row=startupPool.lastObject;
    if(row){
        [startupPool removeLastObject];
        if(!NSEqualRects(row.frame,frame))row.frame=frame;
        row.hovered=NO;row.highlighted=NO;
    }else{
        row=[[StartupRow alloc] initWithFrame:frame];
        row.bordered=NO;
    }
    row.loginStatus=startupStatus();
    target(row,action);
}}

static NSURL *startupBundleURL(void) {
    NSURL *url=NSBundle.mainBundle.bundleURL;
    if (![url.pathExtension.lowercaseString isEqual:@"app"]) return nil;
    NSNumber *readOnly=nil;
    [url getResourceValue:&readOnly forKey:NSURLVolumeIsReadOnlyKey error:nil];
    if (readOnly.boolValue || [url.path containsString:@"/AppTranslocation/"]) return nil;
    return url;
}

@interface StartupCard : NSView
@property(nonatomic) SMAppServiceStatus loginStatus;
@end
@implementation StartupCard
- (BOOL)isOpaque {return YES;}
- (void)drawRect:(NSRect)dirty {fill(dirty,0,ink(6));}
@end

// Pass the actual file URL to System Settings, without offering move or delete.
static NSDragOperation startupOperations(NSDraggingContext context) {
    return context==NSDraggingContextOutsideApplication ? NSDragOperationCopy|NSDragOperationLink|NSDragOperationGeneric : NSDragOperationNone;
}
@interface StartupDragView : NSView <NSDraggingSource>
@property(nonatomic,copy) NSURL *appURL;
@property(nonatomic) BOOL added;
- (NSDraggingItem *)dragItemAtPoint:(NSPoint)point;
@end
@implementation StartupDragView
- (BOOL)acceptsFirstMouse:(NSEvent *)event {return YES;}
- (void)resetCursorRects {
    if(self.appURL)[self addCursorRect:self.bounds cursor:NSCursor.openHandCursor];
}
- (void)drawRect:(NSRect)dirty {
    NSBezierPath *outline=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.5,0.5) xRadius:13 yRadius:13];
    [ink(self.added?15:18) setFill];[outline fill];
    CGFloat dash[]={4,3};
    if(!self.added)[outline setLineDash:dash count:2 phase:0];
    [[ink(self.added?3:17) colorWithAlphaComponent:self.added?0.25:0.65] setStroke];[outline stroke];
    artwork(NSMakeRect(16,10,56,56),1,NO);
    [@"Cloudy" drawAtPoint:NSMakePoint(84,40)
            withAttributes:@{NSFontAttributeName:typeface(15,1),NSForegroundColorAttributeName:ink(0)}];
    [self.accessibilityHelp drawAtPoint:NSMakePoint(84,20)
            withAttributes:@{NSFontAttributeName:typeface(13,0),NSForegroundColorAttributeName:ink(self.added?3:17)}];
    if(self.added)startupCheck(NSMakeRect(NSWidth(self.bounds)-34,30,16,16));
}
- (NSDraggingItem *)dragItemAtPoint:(NSPoint)point {
    if (!self.appURL) return nil;
    NSImage *icon=[NSWorkspace.sharedWorkspace iconForFile:self.appURL.path];
    NSDraggingItem *drag=[[NSDraggingItem alloc] initWithPasteboardWriter:self.appURL];
    [drag setDraggingFrame:NSMakeRect(point.x-32,point.y-32,64,64) contents:icon];
    return drag;
}
- (void)mouseDown:(NSEvent *)event {
    // Keep receiving drags even when System Settings is the active application.
}
- (void)mouseDragged:(NSEvent *)event {
    NSDraggingItem *drag=[self dragItemAtPoint:[self convertPoint:event.locationInWindow fromView:nil]];
    if (drag) [self beginDraggingSessionWithItems:@[drag] event:event source:self];
}
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    return startupOperations(context);
}
@end

static void startupLabel(NSString *text,CGFloat top,CGFloat height,CGFloat size,BOOL heading) {
    NSTextField *label=[NSTextField wrappingLabelWithString:text];
    label.font=typeface(size,heading);
    label.textColor=ink(heading?0:1);
    label.frame=NSMakeRect(20,NSHeight(startupGuide.contentView.bounds)-top-height,308,height);
    [startupGuide.contentView addSubview:label];
}
static void showStartupStatus(SMAppServiceStatus status) {
    StartupCard *card=[[StartupCard alloc] initWithFrame:startupGuide.contentView.bounds];
    card.loginStatus=status;
    startupGuide.contentView=card;
    BOOL added=status==SMAppServiceStatusEnabled;
    BOOL pending=status==SMAppServiceStatusRequiresApproval;
    StartupDragView *tile=[[StartupDragView alloc] initWithFrame:NSMakeRect(20,165,308,76)];
    tile.added=added;
    if(!added && !pending)tile.appURL=startupBundleURL();
    BOOL installed=tile.appURL!=nil || capturing;
    if(added) {
        startupLabel(@"Startup is on",18,24,18,YES);
        startupLabel(@"Cloudy will appear in the menu bar when you sign in to your Mac.",49,43,13,NO);
        [tile setAccessibilityHelp:@"Added to Login Items"];
        startupLabel(@"To turn it off, select Cloudy in Open at Login and click −.",190,42,13,NO);
        startupLabel(@"Quitting Cloudy won’t remove it from Login Items.",237,39,12,NO);
    } else if(pending) {
        startupLabel(@"Startup needs approval",18,24,18,YES);
        startupLabel(@"macOS needs your approval before Cloudy can open at login.",49,43,13,NO);
        [tile setAccessibilityHelp:@"Approval required"];
        startupLabel(@"Review Cloudy in Login Items and allow it to open when you log in.",190,42,13,NO);
    } else {
        startupLabel(@"Start Cloudy at login",18,24,18,YES);
        startupLabel(installed?@"Drag Cloudy into the Open at Login list in System Settings."
                              :@"Move Cloudy to Applications, then open it from there to set up automatic startup.",49,43,13,NO);
        [tile setAccessibilityHelp:installed?@"Drag to Open at Login":@"Install in Applications first"];
        startupLabel(installed?@"Or click + under the list and choose Cloudy in Applications."
                              :@"In Open at Login, click + and choose the installed copy of Cloudy.",190,42,13,NO);
        startupLabel(@"To stop automatic startup, select Cloudy in the list and click −.",237,39,12,NO);
    }
    [tile setAccessibilityElement:YES];
    [tile setAccessibilityRole:NSAccessibilityImageRole];
    [tile setAccessibilityLabel:[@"Cloudy. " stringByAppendingString:tile.accessibilityHelp]];
    [startupGuide.contentView addSubview:tile];
    for(int i=0;i<2;i++){
        CloudButton *b=[[CloudButton alloc] initWithFrame:NSMakeRect(20+i*159,20,149,36)];
        b.bordered=NO;b.style=i?1:2;b.title=i?@"Open Login Items":@"Back to Cloudy";
        b.target=host;b.action=i?@selector(openLoginItems:):@selector(backToApp:);
        if(!i)b.keyEquivalent=@"\e";
        [startupGuide.contentView addSubview:b];
    }
}
static void prepareStartupGuide(void) {
    if (startupGuide) return;
    startupGuide=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,348,340)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO];
    startupGuide.releasedWhenClosed=NO;
    startupGuide.hidesOnDeactivate=NO;
    startupGuide.floatingPanel=YES;
    startupGuide.level=NSFloatingWindowLevel;
    startupGuide.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    startupGuide.title=@"Cloudy   ·   Startup";
    showStartupStatus(startupStatus());
}
void cloudy_startup(void) { @autoreleasepool {
    if(capturing)return;
    dismissPanel();
    prepareStartupGuide();
    NSRect area=(item.button.window.screen?:NSScreen.mainScreen).visibleFrame;
    [startupGuide setFrameTopLeftPoint:NSMakePoint(NSMaxX(area)-NSWidth(startupGuide.frame)-16,NSMaxY(area)-20)];
    [startupGuide orderFrontRegardless];
    [host openLoginItems:nil];
    // The user may add via + or remove the item, so a drag ending isn't proof.
    // Only check while the floating guide is visible. No background polling.
    __weak NSPanel *shown=startupGuide;
    NSTimer *watchTimer=[NSTimer scheduledTimerWithTimeInterval:1 repeats:YES block:^(NSTimer *t) {
        if(!shown.visible || shown!=startupGuide){[t invalidate];return;}
        SMAppServiceStatus status=startupStatus();
        if(((StartupCard *)shown.contentView).loginStatus!=status)showStartupStatus(status);
    }];
    watchTimer.tolerance=0.2;
}}
