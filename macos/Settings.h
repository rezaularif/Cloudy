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
        SettingsTab *b=[[SettingsTab alloc] initWithFrame:NSMakeRect(i?(width<400?101:123):(width<400?14:22),width<400?43:67,i?(width==240?109:171):78,37)];
        b.bordered=NO;b.cloudflare=i;b.chosen=i==active;b.title=i?(width==240?@"Accounts":@"Cloudflare accounts"):@"General";
        [b setAccessibilityLabel:b.title];[b setAccessibilityValue:b.chosen?@"Selected":@"Unselected"];
        target(b,action?action+i:0);
    }
}}
void cloudy_toggle(int y,int active,int action) { @autoreleasepool {
    NSSwitch *toggle=[[NSSwitch alloc] initWithFrame:NSMakeRect(336,y,42,24)];
    toggle.state=active?NSControlStateValueOn:NSControlStateValueOff;
    [toggle setAccessibilityLabel:@"Build status"];
    target(toggle,action?action+!active:0);
}}

@interface ResizeRow : CloudButton
@property(nonatomic) BOOL expanded;
@property(nonatomic) NSInteger percent;
@end
@implementation ResizeRow
- (void)drawRect:(NSRect)dirty {
    if(self.enabled && (self.highlighted || self.hovered))fill(self.bounds,7,ink(7));
    drawIcon(@"window-resize-x",NSMakeRect(7,5.5,17,17),1);
    [@"Window size" drawAtPoint:NSMakePoint(33,6) withAttributes:@{
        NSFontAttributeName:typeface(13,0),NSForegroundColorAttributeName:ink(0)}];
    NSString *value=[NSString stringWithFormat:@"%ld%%",(long)self.percent];
    [value drawAtPoint:NSMakePoint(120,6.5) withAttributes:@{
        NSFontAttributeName:typeface(12,self.expanded?3:2),NSForegroundColorAttributeName:ink(self.expanded?17:1)}];
    NSDictionary *link=@{NSFontAttributeName:typeface(12,1),NSForegroundColorAttributeName:ink(2)};
    [self.title drawAtPoint:NSMakePoint(344-ceil([self.title sizeWithAttributes:link].width),7) withAttributes:link];
    CGFloat dy=self.expanded?2:-2;
    NSBezierPath *arrow=[NSBezierPath bezierPath];
    [arrow moveToPoint:NSMakePoint(352,14+dy)];
    [arrow lineToPoint:NSMakePoint(357,14-dy)];
    [arrow lineToPoint:NSMakePoint(362,14+dy)];
    arrow.lineWidth=1.4;arrow.lineJoinStyle=NSLineJoinStyleRound;arrow.lineCapStyle=NSLineCapStyleRound;
    [ink(2) setStroke];[arrow stroke];
}
@end

// All distances are in steps so the magnet feels the same at every scale.
// A wider release threshold keeps small reversals from flickering at a tick.
static CGFloat magneticPosition(CGFloat q, NSInteger *locked) {
    q=MIN(4,MAX(0,q));
    NSInteger nearest=lround(q);
    CGFloat distance=fabs(q-nearest);
    if(*locked>=0 && fabs(q-*locked)<=.205)return *locked;
    *locked=distance<=.13?nearest:-1;
    if(*locked>=0)return *locked;
    CGFloat u=MIN(1,(distance-.13)/.29);
    return nearest+(q-nearest)*(.13+.87*u*u*(3-2*u));
}

@interface WindowSlider : NSControl
@property(nonatomic,weak) ResizeRow *row;
@property(nonatomic) NSInteger selected,locked;
@property(nonatomic) CGFloat position;
@property(nonatomic) BOOL dragging;
@end
@implementation WindowSlider
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstResponder {return self.enabled;}
- (void)drawRect:(NSRect)dirty {
    CGFloat x=21+78.5*self.position;
    fill(NSMakeRect(21,15,314,5),2.5,ink(20));
    fill(NSMakeRect(21,15,x-21,5),2.5,ink(10));
    for(int i=0;i<5;i++){
        CGFloat tick=21+78.5*i;
        BOOL selected=i==lround(self.position);
        NSColor *color=tick<=x?ink(10):[ink(1) colorWithAlphaComponent:.5];
        fill(NSMakeRect(tick-3.5,14,7,7),3.5,color);
        NSString *label=[NSString stringWithFormat:@"%d%%",60+i*20];
        NSDictionary *attrs=@{NSFontAttributeName:typeface(11.5,selected?3:2),
                              NSForegroundColorAttributeName:ink(selected?17:1)};
        [label drawAtPoint:NSMakePoint(tick-[label sizeWithAttributes:attrs].width/2,33) withAttributes:attrs];
    }
    if(self.dragging && self.locked>=0)fill(NSMakeRect(x-14,3.5,28,28),14,[ink(10) colorWithAlphaComponent:.17]);
    [NSGraphicsContext saveGraphicsState];
    NSShadow *shadow=[NSShadow new];shadow.shadowColor=[NSColor.blackColor colorWithAlphaComponent:.22];
    shadow.shadowOffset=NSMakeSize(0,-1);shadow.shadowBlurRadius=4;[shadow set];
    fill(NSMakeRect(x-9.5,8,19,19),9.5,NSColor.whiteColor);
    [NSGraphicsContext restoreGraphicsState];
    fill(NSMakeRect(x-3.5,14,7,7),3.5,ink(10));
}
- (void)choose:(NSInteger)stop {
    if(!self.enabled || stop<0 || stop>4)return;
    self.position=stop;
    self.row.percent=60+stop*20;self.row.needsDisplay=YES;
    self.needsDisplay=YES;
    if(self.selected==stop)return;
    self.selected=stop;
    NSAccessibilityPostNotification(self,NSAccessibilityValueChangedNotification);
    enqueue((int)(self.tag+stop));
}
- (void)mouseDown:(NSEvent *)event {
    if(!self.enabled)return;
    [self.window makeFirstResponder:self];
    self.dragging=YES;
    _locked=self.selected;
    // Keep the panel anchored during tracking. Only the release reaches
    // the app loop, so changing the scale cannot move the rail mid-drag.
    while(event) {
        CGFloat x=[self convertPoint:event.locationInWindow fromView:nil].x;
        self.position=magneticPosition((x-21)/78.5,&_locked);
        self.row.percent=60+20*lround(self.position);
        self.row.needsDisplay=YES;self.needsDisplay=YES;
        if(event.type==NSEventTypeLeftMouseUp)break;
        [self displayIfNeeded];[self.row displayIfNeeded];
        event=[self.window nextEventMatchingMask:NSEventMaskLeftMouseDragged|NSEventMaskLeftMouseUp];
    }
    self.dragging=NO;
    [self choose:lround(self.position)];
}
- (void)keyDown:(NSEvent *)event {
    switch(event.keyCode){
        case 123: case 125: [self choose:self.selected-1];break;
        case 124: case 126: [self choose:self.selected+1];break;
        case 115: [self choose:0];break;
        case 119: [self choose:4];break;
        default: [super keyDown:event];
    }
}
- (id)accessibilityValue {return @(60+20*self.selected);}
- (NSString *)accessibilityValueDescription {return [NSString stringWithFormat:@"%@%%",self.accessibilityValue];}
- (BOOL)accessibilityPerformIncrement {
    if(!self.enabled || self.selected==4)return NO;
    [self choose:self.selected+1];return YES;
}
- (BOOL)accessibilityPerformDecrement {
    if(!self.enabled || self.selected==0)return NO;
    [self choose:self.selected-1];return YES;
}
@end

void cloudy_resize_row(int percent,int expanded,int toggle,int select,int y) { @autoreleasepool {
    ResizeRow *row=[[ResizeRow alloc] initWithFrame:NSMakeRect(15,y,370,28)];
    row.bordered=NO;row.expanded=expanded;row.percent=percent;
    row.title=expanded?@"Done":@"Resize";
    [row setAccessibilityLabel:[NSString stringWithFormat:@"Window size, %d%%, %@",percent,row.title]];
    [row setAccessibilityExpanded:expanded];
    target(row,toggle);
    if(!expanded)return;
    WindowSlider *slider=[[WindowSlider alloc] initWithFrame:NSMakeRect(22,y+32,356,54)];
    slider.row=row;slider.selected=(percent-60)/20;slider.position=slider.selected;
    [slider setAccessibilityElement:YES];[slider setAccessibilityRole:NSAccessibilitySliderRole];
    [slider setAccessibilityLabel:@"Window size"];
    [slider setAccessibilityMinValue:@60];[slider setAccessibilityMaxValue:@140];
    target(slider,select);
    [panel makeFirstResponder:slider];
    [slider scrollRectToVisible:slider.bounds];
}}
