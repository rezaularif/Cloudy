// The browser can take focus while this floating, non-modal guide stays visible.
static CGFloat guideStep(NSInteger i) {return 561-83*i-(i==4?75:0);}
@interface GuideCard : NSView
@end
@implementation GuideCard
- (BOOL)isOpaque {return YES;}
- (void)drawRect:(NSRect)dirty {
    fill(dirty,0,ink(6));
    for(NSInteger i=0;i<5;i++)fill(NSMakeRect(19,guideStep(i)-3,24,24),12,ink(14));
    fill(NSMakeRect(51,226,283,31),8,ink(9));
}
@end
static void closeGuide(void){[guide orderOut:nil];}
static void prepareGuide(void) {
    if(!guide){
        guide=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,362,596)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        guide.contentView=[[GuideCard alloc] initWithFrame:guide.contentView.bounds];
        guide.releasedWhenClosed=NO;guide.hidesOnDeactivate=NO;guide.floatingPanel=YES;
        guide.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
        guide.title=@"Cloudy   ·   Token guide";
        NSArray *steps=@[
            @[@"Create a token",@"In Cloudflare, click Create token. Name it Cloudy Monitor."],
            @[@"Choose an account policy",@"Select Start from scratch, then Start with an Account policy."],
            @[@"Limit access to one account",@"Keep Include. Replace All accounts with the account you want to monitor."],
            @[@"Allow analytics",@"Expand Analytics & Logs, or search for Account Analytics. Select Read only."],
            @[@"Copy your token",@"Continue to summary → Create token. Paste the new token into Cloudy."]];
        for(NSInteger i=0;i<5;i++) {
            CGFloat y=guideStep(i);
            NSTextField *number=[NSTextField labelWithString:@(i+1).stringValue];
            number.frame=NSMakeRect(19,y-2,24,22);number.textColor=ink(2);number.alignment=NSTextAlignmentCenter;
            number.font=typeface(14,1);[guide.contentView addSubview:number];
            NSTextField *title=[NSTextField labelWithString:steps[i][0]];
            title.frame=NSMakeRect(51,y,294,20);title.font=typeface(13,1);[guide.contentView addSubview:title];
            NSTextField *body=[NSTextField wrappingLabelWithString:steps[i][1]];
            body.frame=NSMakeRect(51,y-54,294,52);body.font=typeface(13,0);body.textColor=NSColor.secondaryLabelColor;
            [guide.contentView addSubview:body];
        }
        NSTextField *sample=[NSTextField labelWithString:@"Account Analytics"];
        NSTextField *read=[NSTextField labelWithString:@"✓ Read"];
        read.frame=NSMakeRect(236,231,85,20);read.alignment=NSTextAlignmentRight;read.font=typeface(13,1);read.textColor=ink(17);
        [guide.contentView addSubview:read];
        sample.frame=NSMakeRect(61,231,264,20);sample.font=typeface(13,1);sample.textColor=ink(17);[guide.contentView addSubview:sample];
        NSTextField *builds=[NSTextField wrappingLabelWithString:@"Optional for build status only\nWorkers → Metadata Read-Only"];
        builds.frame=NSMakeRect(51,178,294,40);builds.font=typeface(12,0);builds.textColor=NSColor.secondaryLabelColor;
        [guide.contentView addSubview:builds];
        for(int i=0;i<2;i++){
            CloudButton *b=[[CloudButton alloc] initWithFrame:NSMakeRect(19+i*167,33,157,36)];
            b.bordered=NO;b.style=i?1:2;b.title=i?@"Open Cloudflare":@"Back to Cloudy";
            b.target=host;b.action=i?@selector(showTokens:):@selector(backToApp:);
            [guide.contentView addSubview:b];
        }
        NSTextField *foot=[NSTextField labelWithString:@"No edit or billing permissions are required."];
        foot.font=typeface(11,0);foot.textColor=NSColor.secondaryLabelColor;foot.alignment=NSTextAlignmentCenter;
        foot.frame=NSMakeRect(10,8,342,17);[guide.contentView addSubview:foot];
        NSRect area=(item.button.window.screen?:NSScreen.mainScreen).visibleFrame;
        [guide setFrameTopLeftPoint:NSMakePoint(NSMaxX(area)-385,NSMaxY(area)-22)];
    }
}
static void showGuide(void) {
    if(mode==2)return;
    prepareGuide();[guide orderFrontRegardless];
}
void cloudy_guide(int openBrowser) { @autoreleasepool {
    if(mode==2)return;
    dismissPanel();showGuide();if(openBrowser)[host showTokens:nil];
}}
