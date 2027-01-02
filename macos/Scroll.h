// The clip view still handles wheel, trackpad, keyboard and elastic scrolling.
// Only the thumb floats over it. A system scroller can reserve a gutter when
// macOS switches input devices, changing the width of the fixed-size canvas.
static const CGFloat scrollHitWidth=14;

@interface CloudThumb : NSView {
    BOOL _hovered, _dragging;
    CGFloat _grabOffset;
}
@property(nonatomic,readonly) CALayer *bar;
- (void)refresh;
- (void)reveal;
@end

@interface CloudScrollView : NSScrollView
@property(nonatomic,readonly) CloudThumb *thumb;
@end

@implementation CloudScrollView
- (instancetype)initWithFrame:(NSRect)frame {
    if((self=[super initWithFrame:frame])){
        self.drawsBackground=NO;
        self.borderType=NSNoBorder;
        self.hasVerticalScroller=NO;
    }
    return self;
}
- (CGFloat)endInset { return self.layer.cornerRadius ?: 6; }
- (void)reflectScrolledClipView:(NSClipView *)clip {
    [super reflectScrolledClipView:clip];
    CGFloat visible=NSHeight(clip.bounds), total=NSHeight(clip.documentView.frame);
    CGFloat inset=self.endInset, track=NSHeight(self.bounds)-2*inset;
    if(total<=visible || visible<=0 || track<=1 || NSWidth(self.bounds)<scrollHitWidth){
        [_thumb removeFromSuperview];
        _thumb=nil;
        return;
    }
    if(!_thumb){
        _thumb=[[CloudThumb alloc] initWithFrame:NSZeroRect];
        [self addSubview:_thumb positioned:NSWindowAbove relativeTo:nil];
    }
    // Limit rubber-band overscroll to the same two rounded endpoints.
    CGFloat length=MIN(track-1,MAX(24,round(track*visible/total)));
    CGFloat fraction=MIN(1,MAX(0,NSMinY(clip.bounds)/(total-visible)));
    CGFloat y=inset+(track-length)*(self.isFlipped?fraction:1-fraction);
    NSRect frame=NSMakeRect(NSWidth(self.bounds)-scrollHitWidth,y,scrollHitWidth,length);
    NSRect old=_thumb.frame;
    if(!NSEqualRects(frame,old))_thumb.frame=frame;
    if(!NSEqualSizes(frame.size,old.size))[_thumb refresh];
    else if(frame.origin.y!=old.origin.y)[_thumb reveal];
}
- (void)setScrollerStyle:(NSScrollerStyle)style {
    [super setScrollerStyle:style];
    [_thumb refresh];
}
- (id)accessibilityVerticalScrollBar { return _thumb; }
@end

@implementation CloudThumb
- (instancetype)initWithFrame:(NSRect)frame {
    if((self=[super initWithFrame:frame])){
        self.wantsLayer=YES;
        _bar=[CALayer layer];
        _bar.anchorPoint=CGPointMake(1,.5);
        _bar.actions=@{@"opacity":NSNull.null};
        [self.layer addSublayer:_bar];
        [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
            options:NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect
            owner:self userInfo:nil]];
    }
    return self;
}
- (BOOL)isFlipped { return YES; }
- (CloudScrollView *)scroll { return (CloudScrollView *)self.superview; }
- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self refresh];
}
- (void)refresh {
    BOOL active=_hovered || _dragging, dark=darkAppearance(self.effectiveAppearance);
    CGFloat thickness=active?5:3;
    NSColor *color=dark?rgb(0xdbd4d1):rgb(0x61768e);
    // Animate only the inward expansion. Scrolling and resizing track input directly.
    BOOL animate=!_dragging && _bar.bounds.size.width!=thickness &&
        _bar.bounds.size.height==NSHeight(self.bounds) && !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
    [CATransaction begin];
    [CATransaction setDisableActions:!animate];
    [CATransaction setAnimationDuration:.12];
    _bar.frame=CGRectMake(NSWidth(self.bounds)-5-thickness,0,thickness,NSHeight(self.bounds));
    _bar.cornerRadius=thickness/2;
    _bar.backgroundColor=[color colorWithAlphaComponent:active?(dark?.81:.875):(dark?.55:.6)].CGColor;
    _bar.opacity=active || self.scroll.scrollerStyle==NSScrollerStyleLegacy;
    [_bar removeAnimationForKey:@"fade"];
    [CATransaction commit];
}
- (void)reveal {
    if(_bar.opacity || !self.window)return;
    // One compositor animation, with no timer or canvas redraw while idle.
    CABasicAnimation *fade=[CABasicAnimation animationWithKeyPath:@"opacity"];
    fade.fromValue=@1;fade.toValue=@0;
    fade.beginTime=CACurrentMediaTime()+.75;
    fade.fillMode=kCAFillModeBackwards;
    fade.duration=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion?0.001:.18;
    [_bar addAnimation:fade forKey:@"fade"];
}
- (void)mouseEntered:(NSEvent *)event { (void)event;_hovered=YES;[self refresh]; }
- (void)mouseExited:(NSEvent *)event { (void)event;_hovered=NO;[self refresh];[self reveal]; }
- (void)mouseDown:(NSEvent *)event {
    _grabOffset=[self convertPoint:event.locationInWindow fromView:nil].y;
    _dragging=YES;
    [self refresh];
}
- (void)mouseDragged:(NSEvent *)event {
    CloudScrollView *scroll=self.scroll;
    CGFloat travel=NSHeight(scroll.bounds)-2*scroll.endInset-NSHeight(self.frame);
    if(!_dragging || travel<=0)return;
    CGFloat y=[scroll convertPoint:event.locationInWindow fromView:nil].y;
    if(!scroll.isFlipped)y=NSHeight(scroll.bounds)-y;
    [self scrollToFraction:(y-scroll.endInset-_grabOffset)/travel];
}
- (void)mouseUp:(NSEvent *)event {
    _dragging=NO;
    _hovered=NSPointInRect([self convertPoint:event.locationInWindow fromView:nil],self.bounds);
    [self refresh];
    [self reveal];
}
- (void)scrollToFraction:(CGFloat)fraction {
    NSClipView *clip=self.scroll.contentView;
    CGFloat range=NSHeight(clip.documentView.frame)-NSHeight(clip.bounds);
    if(range<=0)return;
    [clip scrollToPoint:NSMakePoint(NSMinX(clip.bounds),range*MIN(1,MAX(0,fraction)))];
    [self.scroll reflectScrolledClipView:clip];
}
- (BOOL)isAccessibilityElement { return YES; }
- (NSString *)accessibilityRole { return NSAccessibilityScrollBarRole; }
- (NSAccessibilityOrientation)accessibilityOrientation { return NSAccessibilityOrientationVertical; }
- (id)accessibilityMinValue { return @0; }
- (id)accessibilityMaxValue { return @1; }
- (id)accessibilityValue {
    NSClipView *clip=self.scroll.contentView;
    CGFloat range=NSHeight(clip.documentView.frame)-NSHeight(clip.bounds);
    return @(range>0?MIN(1,MAX(0,NSMinY(clip.bounds)/range)):0);
}
- (void)setAccessibilityValue:(id)value { [self scrollToFraction:[value doubleValue]]; }
- (BOOL)accessibilityPerformIncrement { [self.scroll pageDown:nil];return YES; }
- (BOOL)accessibilityPerformDecrement { [self.scroll pageUp:nil];return YES; }
@end
