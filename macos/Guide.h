// The browser can take focus while this floating, non-modal guide stays visible.
static const CGFloat stepTop[]={15,66,131,182,624};
static const CGFloat permissionLeft[]={297,236,218,236};
static CGFloat permissionTop(int row){return 247+82*row;}
@interface GuideCard : NSView
@end
@implementation GuideCard
- (BOOL)isOpaque {return YES;}
- (BOOL)isFlipped {return YES;}
- (void)drawRect:(NSRect)dirty {
    fill(dirty,0,ink(6));
    for(int i=0;i<5;i++)fill(NSMakeRect(20,stepTop[i]-3,25,25),9,ink(14));
    // These examples match Cloudflare's controls. They never accept clicks.
    for(int i=0;i<4;i++) {
        CGFloat y=permissionTop(i), x=permissionLeft[i];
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
        if(i==1 || i==3) {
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
    CGFloat scale=MIN(1,(NSHeight(area)-58)/782);
    guide=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,400*scale,782*scale)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO];
    guide.contentView=[[GuideCard alloc] initWithFrame:guide.contentView.bounds];
    guide.contentView.bounds=NSMakeRect(0,0,400,782);
    guide.releasedWhenClosed=NO;guide.hidesOnDeactivate=NO;guide.floatingPanel=YES;
    guide.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    guide.title=@"Cloudy   ·   Token guide";
    NSArray *steps=@[
        @[@"Create a token",@"Choose Create token. Name it Cloudy Monitor."],
        @[@"Choose an account policy",@"Choose Start from scratch, then Start with an Account policy."],
        @[@"Limit access to one account",@"Keep Include and select your account."],
        @[@"Choose read permissions",@"Account Analytics gives you traffic stats. Add the optional permissions below as needed."],
        @[@"Copy your token",@"Select Continue to summary → Create token. Paste your token into Cloudy."]];
    for(int i=0;i<5;i++) {
        CGFloat y=stepTop[i];
        guideLabel(@(i+1).stringValue,NSMakeRect(20,y+1,25,21),13,1,ink(2)).alignment=NSTextAlignmentCenter;
        guideLabel(steps[i][0],NSMakeRect(58,y,325,20),14,1,ink(0));
        guideLabel(steps[i][1],NSMakeRect(58,y+22,322,53),13,0,ink(1));
    }
    NSArray *groups=@[@"Analytics & Logs",@"Developer Platform",@"Developer Platform",@"Account & Billing"];
    NSArray *purposes=@[@"Required",@"Optional · Pages",@"Optional · Builds",@"Optional · Plan"];
    NSArray *resources=@[@"Account Analytics",@"Cloudflare Pages",@"Workers",@"Billing"];
    for(int i=0;i<4;i++) {
        CGFloat y=permissionTop(i), x=permissionLeft[i];
        guideLabel(groups[i],NSMakeRect(88,y+7,160,20),13,1,ink(0));
        guideLabel(purposes[i],NSMakeRect(249,y+8,118,18),12,1,ink(i?1:2)).alignment=NSTextAlignmentRight;
        guideLabel(resources[i],NSMakeRect(87,y+45,x-91,21),13,1,ink(17));
        NSString *choice=i==2?@"Metadata Read":@"Read";
        NSTextField *read=guideLabel(choice,NSMakeRect(x+32,y+44,i==2?118:42,22),14,0,rgb(0x171717));
        [read setAccessibilityLabel:[NSString stringWithFormat:@"%@, %@ selected in Cloudflare",resources[i],choice]];
        if(i==1 || i==3) [guideLabel(@"Edit",NSMakeRect(332,y+44,38,22),14,0,rgb(0x171717)) setAccessibilityLabel:@"Edit unchecked"];
    }
    guideLabel(@"Billing Read includes invoices and your billing profile. Cloudy only checks subscriptions.",
        NSMakeRect(58,577,326,43),12,0,ink(1));
    for(int i=0;i<2;i++) {
        CloudButton *b=[[CloudButton alloc] initWithFrame:NSMakeRect(22+i*183,692,173,38)];
        b.bordered=NO;b.style=i?1:2;b.title=i?@"Open Cloudflare":@"Back to Cloudy";
        b.target=host;b.action=i?@selector(showTokens:):@selector(backToApp:);
        [guide.contentView addSubview:b];
    }
    guideLabel(@"Choose Read for Cloudflare Pages. Leave Edit off.",NSMakeRect(12,749,376,24),12,0,ink(1)).alignment=NSTextAlignmentCenter;
    [guide setFrameTopLeftPoint:NSMakePoint(NSMaxX(area)-NSWidth(guide.frame)-20,NSMaxY(area)-16)];
}
void cloudy_guide(int openBrowser) { @autoreleasepool {
    if(capturing)return;
    dismissPanel();prepareGuide();[guide orderFrontRegardless];if(openBrowser)[host showTokens:nil];
}}
