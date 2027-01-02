void cloudy_toggle(const void *p,size_t n,int y,int active,int action) { @autoreleasepool {
    NSRect frame=NSMakeRect(336,y,42,24);
    NSSwitch *toggle=switchPool.lastObject;
    if(toggle){
        [switchPool removeLastObject];
        if(!NSEqualRects(toggle.frame,frame))toggle.frame=frame;
    }else{
        toggle=[[NSSwitch alloc] initWithFrame:frame];
    }
    NSControlStateValue want=active?NSControlStateValueOn:NSControlStateValueOff;
    if(toggle.state!=want)toggle.state=want;
    [toggle setAccessibilityLabel:string(p,n)];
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
    if(NSWidth(self.bounds)<300)return;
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
enum { LastSizeStop=9, FirstPercent=60, PercentStep=10 };
static const CGFloat railInset=16, railStep=36;
static CGFloat magneticPosition(CGFloat q, NSInteger *locked) {
    q=MIN(LastSizeStop,MAX(0,q));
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
    CGFloat x=railInset+railStep*self.position;
    fill(NSMakeRect(railInset,15,railStep*LastSizeStop,5),2.5,ink(20));
    fill(NSMakeRect(railInset,15,x-railInset,5),2.5,ink(10));
    for(int i=0;i<=LastSizeStop;i++){
        CGFloat tick=railInset+railStep*i;
        BOOL selected=i==lround(self.position);
        NSColor *color=tick<=x?ink(10):[ink(1) colorWithAlphaComponent:.5];
        fill(NSMakeRect(tick-3.5,14,7,7),3.5,color);
        NSString *label=[NSString stringWithFormat:@"%d%%",FirstPercent+i*PercentStep];
        NSDictionary *attrs=@{NSFontAttributeName:typeface(10,selected?3:2),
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
    if(!self.enabled || stop<0 || stop>LastSizeStop)return;
    self.position=stop;
    self.row.percent=FirstPercent+stop*PercentStep;self.row.needsDisplay=YES;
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
        self.position=magneticPosition((x-railInset)/railStep,&_locked);
        self.row.percent=FirstPercent+PercentStep*lround(self.position);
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
        case 119: [self choose:LastSizeStop];break;
        default: [super keyDown:event];
    }
}
- (id)accessibilityValue {return @(FirstPercent+PercentStep*self.selected);}
- (NSString *)accessibilityValueDescription {return [NSString stringWithFormat:@"%@%%",self.accessibilityValue];}
- (BOOL)accessibilityPerformIncrement {
    if(!self.enabled || self.selected==LastSizeStop)return NO;
    [self choose:self.selected+1];return YES;
}
- (BOOL)accessibilityPerformDecrement {
    if(!self.enabled || self.selected==0)return NO;
    [self choose:self.selected-1];return YES;
}
@end

void cloudy_resize_row(int percent,int expanded,int toggle,int select,int y) { @autoreleasepool {
    NSRect frame=NSMakeRect(15,y,expanded && percent!=100?174:370,28);
    ResizeRow *row=resizePool.lastObject;
    if(row){
        [resizePool removeLastObject];
        if(!NSEqualRects(row.frame,frame))row.frame=frame;
        row.hovered=NO;row.highlighted=NO;
    }else{
        row=[[ResizeRow alloc] initWithFrame:frame];
        row.bordered=NO;
    }
    row.expanded=expanded;row.percent=percent;
    row.title=expanded?@"Done":@"Resize";
    [row setAccessibilityLabel:[NSString stringWithFormat:@"Window size, %d%%, %@",percent,row.title]];
    [row setAccessibilityExpanded:expanded];
    row.needsDisplay=YES;
    target(row,toggle);
    if(!expanded)return;
    if(percent!=100) {
        cloudy_button("Reset to 100%",13,200,y,107,28,3,select?select+4:0);
        cloudy_button("Done",4,314,y,70,28,3,toggle);
    }
    WindowSlider *slider=[[WindowSlider alloc] initWithFrame:NSMakeRect(22,y+32,356,54)];
    slider.row=row;slider.selected=(percent-FirstPercent)/PercentStep;slider.position=slider.selected;
    [slider setAccessibilityElement:YES];[slider setAccessibilityRole:NSAccessibilitySliderRole];
    [slider setAccessibilityLabel:@"Window size"];
    [slider setAccessibilityMinValue:@60];[slider setAccessibilityMaxValue:@150];
    target(slider,select);
    [panel makeFirstResponder:slider];
    [slider scrollRectToVisible:slider.bounds];
}}
