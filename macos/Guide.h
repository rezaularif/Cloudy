// The browser can take focus while this floating, non-modal guide stays visible.
static const CGFloat stepTop[]={17,76,147,220,532};
@interface GuideCard : NSView
@end
@implementation GuideCard
- (BOOL)isOpaque {return YES;}
- (BOOL)isFlipped {return YES;}
- (void)drawRect:(NSRect)dirty {
    fill(dirty,0,ink(6));
    for(int i=0;i<5;i++)fill(NSMakeRect(20,stepTop[i]-3,25,25),9,ink(14));
    // These examples match Cloudflare's controls. They never accept clicks.
    for(int i=0;i<2;i++) {
        CGFloat y=309+85*i, x=i?236:297;
        fill(NSMakeRect(58,y,320,76),10,ink(8));
        fill(NSMakeRect(59,y+1,318,74),9,ink(6));
        fill(NSMakeRect(59,y+31,318,44),9,ink(9));
        fill(NSMakeRect(59,y+31,318,13),0,ink(9));
        segment(NSMakePoint(72,y+13),NSMakePoint(77,y+18),1.2,ink(0));
        segment(NSMakePoint(77,y+18),NSMakePoint(82,y+13),1.2,ink(0));
        NSRect control=NSMakeRect(x,y+36,371-x,34);
        fill(control,7,rgb(0xe1e1e1));
        fill(NSInsetRect(control,1,1),6,NSColor.whiteColor);
        NSRect box=NSMakeRect(x+7,y+43,20,20);
        fill(box,6,rgb(0x080808));
        drawIcon(@"check",NSInsetRect(box,3,3),5);
        if(i) {
            fill(NSMakeRect(310,y+44,18,18),5,rgb(0xd5d5d5));
            fill(NSMakeRect(311,y+45,16,16),4,NSColor.whiteColor);
        }
    }
}
@end

static void closeGuide(void){
    [guide orderOut:nil];
    [startupGuide orderOut:nil];
    startupGuide=nil;
}
static NSTextField *guideLabel(NSString *text,NSRect frame,CGFloat size,int weight,NSColor *color) {
    NSTextField *label=[NSTextField wrappingLabelWithString:text];
    label.frame=frame;label.font=typeface(size,weight);label.textColor=color;
    [guide.contentView addSubview:label];return label;
}
static void prepareGuide(void) {
    if(guide)return;
    NSRect area=availableFrame();
    CGFloat scale=MIN(1,(NSHeight(area)-58)/700);
    guide=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,400*scale,700*scale)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO];
    guide.contentView=[[GuideCard alloc] initWithFrame:guide.contentView.bounds];
    guide.contentView.bounds=NSMakeRect(0,0,400,700);
    guide.releasedWhenClosed=NO;guide.hidesOnDeactivate=NO;guide.floatingPanel=YES;
    guide.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    guide.title=@"Cloudy   ·   Token guide";
    NSArray *steps=@[
        @[@"Create a token",@"Click Create token and name it Cloudy Monitor."],
        @[@"Choose an account policy",@"Click Start from scratch, then Start with an Account policy."],
        @[@"Limit access to one account",@"Keep Include. Change All accounts to the one you want to monitor."],
        @[@"Choose read permissions",@"Use Account Analytics for traffic stats. Add Billing to detect your Workers plan and billing cycle."],
        @[@"Copy your token",@"Click Continue to summary, then Create token. Paste the token into Cloudy."]];
    for(int i=0;i<5;i++) {
        CGFloat y=stepTop[i];
        guideLabel(@(i+1).stringValue,NSMakeRect(20,y+1,25,21),13,1,ink(2)).alignment=NSTextAlignmentCenter;
        guideLabel(steps[i][0],NSMakeRect(58,y,325,20),14,1,ink(0));
        guideLabel(steps[i][1],NSMakeRect(58,y+22,322,53),13,0,ink(1));
    }
    for(int i=0;i<2;i++) {
        CGFloat y=309+85*i;
        guideLabel(i?@"Account & Billing":@"Analytics & Logs",NSMakeRect(88,y+7,172,20),13,1,ink(0));
        guideLabel(i?@"Optional":@"Required",NSMakeRect(277,y+8,90,18),12,1,ink(i?1:2)).alignment=NSTextAlignmentRight;
        guideLabel(i?@"Billing":@"Account Analytics",NSMakeRect(87,y+45,167,21),13,1,ink(17));
        NSTextField *read=guideLabel(@"Read",NSMakeRect(i?268:329,y+44,42,22),14,0,rgb(0x171717));
        [read setAccessibilityLabel:@"Read selected in Cloudflare"];
        if(i) [guideLabel(@"Edit",NSMakeRect(332,y+44,38,22),14,0,rgb(0x171717)) setAccessibilityLabel:@"Edit unchecked"];
    }
    guideLabel(@"Billing Read also allows access to invoices and your billing profile. Cloudy only checks subscriptions.",
        NSMakeRect(58,480,326,48),12,0,ink(1));
    for(int i=0;i<2;i++) {
        CloudButton *b=[[CloudButton alloc] initWithFrame:NSMakeRect(22+i*183,610,173,38)];
        b.bordered=NO;b.style=i?1:2;b.title=i?@"Open Cloudflare":@"Back to Cloudy";
        b.target=host;b.action=i?@selector(showTokens:):@selector(backToApp:);
        [guide.contentView addSubview:b];
    }
    guideLabel(@"Optional for builds · Workers → Metadata Read-Only",NSMakeRect(12,667,376,24),12,0,ink(1)).alignment=NSTextAlignmentCenter;
    [guide setFrameTopLeftPoint:NSMakePoint(NSMaxX(area)-NSWidth(guide.frame)-20,NSMaxY(area)-16)];
}
static void showGuide(void) {
    if(mode==2)return;
    prepareGuide();[guide orderFrontRegardless];
}
void cloudy_guide(int openBrowser) { @autoreleasepool {
    if(mode==2)return;
    dismissPanel();showGuide();if(openBrowser)[host showTokens:nil];
}}
