// One accessible target per tab, including the icon and label.
@interface SettingsTab : CloudButton
@property(nonatomic) BOOL chosen,cloudflare;
@end
@implementation SettingsTab
- (void)drawRect:(NSRect)dirty {
    BOOL hot=self.enabled && (self.hovered || self.highlighted);
    NSDictionary *label=@{NSFontAttributeName:typeface(13,self.chosen?1:0),
                           NSForegroundColorAttributeName:ink(self.chosen||hot?0:1)};
    if(self.cloudflare)drawIcon(@"cloudflare",NSMakeRect(3,10,24,11),0);
    else drawIcon(@"sliders",NSMakeRect(2,7,17,17),self.chosen?10:1);
    [self.title drawAtPoint:NSMakePoint(self.cloudflare?35:26,7) withAttributes:label];
    if(self.chosen || hot)fill(NSMakeRect(0,35,NSWidth(self.bounds),2),1,ink(self.chosen?10:8));
}
@end

void cloudy_settings_tabs(int active,int action) { @autoreleasepool {
    for(int i=0;i<2;i++) {
        SettingsTab *b=[[SettingsTab alloc] initWithFrame:NSMakeRect(i?123:22,67,i?160:78,37)];
        b.bordered=NO;b.cloudflare=i;b.chosen=i==active;b.title=i?@"Cloudflare account":@"General";
        [b setAccessibilityLabel:b.title];[b setAccessibilityValue:b.chosen?@"Selected":@"Unselected"];
        target(b,action?action+i:0);
    }
}}
void cloudy_toggle(int active,int action) { @autoreleasepool {
    NSSwitch *toggle=[[NSSwitch alloc] initWithFrame:NSMakeRect(336,319,42,24)];
    toggle.state=active?NSControlStateValueOn:NSControlStateValueOff;
    [toggle setAccessibilityLabel:@"Build status"];
    target(toggle,action?action+!active:0);
}}
