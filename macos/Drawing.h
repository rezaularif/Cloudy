#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

static NSString *string(const void *bytes,size_t n) {
    return [[NSString alloc] initWithBytes:bytes length:n encoding:NSUTF8StringEncoding] ?: @"";
}
static BOOL darkAppearance(NSAppearance *app) {
    return [[app bestMatchFromAppearancesWithNames:@[NSAppearanceNameDarkAqua,NSAppearanceNameAqua]] isEqual:NSAppearanceNameDarkAqua];
}
static NSColor *rgb(unsigned n) {
    return [NSColor colorWithSRGBRed:(n>>16)/255.0 green:((n>>8)&255)/255.0 blue:(n&255)/255.0 alpha:1];
}
// Ink, secondary, link, good, warning, white, paper, wash, rule, plan,
// usage, blue, violet, muted, blue wash, green wash, violet wash, amber,
// amber wash, foot, gauge, overage.
static NSColor *ink(int i) {
    static const unsigned day[]={0x17243b,0x536681,0x2765bb,0x087955,0xc43e2a,0xffffff,0xffffff,
        0xf0f3f7,0xe1e7ef,0xffeddd,0xff6217,0x4279ee,0x915cdb,0x6b7890,0xe9f1ff,0xe3f7f1,0xf3ebff,0xb44c0e,
        0xffefe3,0xf8fafc,0xd6dee8,0xe95455};
    static const unsigned night[]={0xf5efec,0xbfb9b7,0x90bbff,0x65dbac,0xff9687,0xffffff,0x171616,
        0x292727,0x322f2f,0x38251b,0xff7933,0x91b4ff,0xc6a0fa,0xa29d9d,0x223049,0x153a32,0x332549,0xffad79,
        0x412a1f,0x1e1d1d,0x413e3d,0xff7872};
    static NSColor *palette[sizeof(day)/sizeof(*day)];
    if(i<0 || (unsigned)i>=sizeof(day)/sizeof(*day)) i=0;
    if(!palette[i]) {
        NSColor *d=rgb(day[i]), *n=rgb(night[i]);
        palette[i]=[NSColor colorWithName:nil dynamicProvider:^NSColor *(NSAppearance *a) { return darkAppearance(a)?n:d; }];
    }
    return palette[i];
}
static void fill(NSRect rect,CGFloat radius,NSColor *c) {
    [c setFill];
    if (radius==0) NSRectFillUsingOperation(rect,NSCompositingOperationSourceOver);
    else [[NSBezierPath bezierPathWithRoundedRect:rect xRadius:radius yRadius:radius] fill];
}
static void segment(NSPoint a,NSPoint b,CGFloat thickness,NSColor *color) {
    [color setStroke];NSBezierPath *p=[NSBezierPath bezierPath];p.lineWidth=thickness;
    [p moveToPoint:a];[p lineToPoint:b];[p stroke];
}
static NSString *resource(NSString *name) {
    NSString *base=NSBundle.mainBundle.resourcePath;
    NSString *path=[base stringByAppendingPathComponent:name];
    if ([NSFileManager.defaultManager fileExistsAtPath:path]) return path;
    return [name hasPrefix:@"Icons/"]?[@"macos" stringByAppendingPathComponent:name]:[@"build/Assets" stringByAppendingPathComponent:name];
}
static NSImage *glyph(NSString *name) {
    static NSMutableDictionary *images;
    if (!images) images=[NSMutableDictionary new];
    NSImage *im=images[name];
    if(!im) {
        im=[[NSImage alloc] initWithContentsOfFile:resource([NSString stringWithFormat:@"Icons/%@.svg",name])];
        if(im) { im.template=![name hasPrefix:@"cloudflare"]; images[name]=im; }
    }
    return im;
}
static NSImage *tintedGlyph(NSString *name,CGFloat size,int tint) {
    NSImage *im=glyph(name);
    return [NSImage imageWithSize:NSMakeSize(size,size) flipped:YES drawingHandler:^BOOL(NSRect r){
        [im drawInRect:r fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        [ink(tint) setFill];NSRectFillUsingOperation(r,NSCompositingOperationSourceIn);
        return YES;
    }];
}
static void drawIcon(NSString *name,NSRect b,int tint) {
    NSImage *icon=[name hasPrefix:@"cloudflare"]?glyph(name):tintedGlyph(name,NSWidth(b),tint);
    [icon drawInRect:b fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
static void sky(NSRect b,BOOL dark) {
    [NSGraphicsContext saveGraphicsState];NSRectClip(b);
    NSColor *base=ink(6);
    NSColor *start=rgb(dark?0x1c1918:0xffe9d5);
    [[[NSGradient alloc] initWithStartingColor:start endingColor:base] drawInRect:b angle:90];
    if (!dark) {
        for (int i=0;i<2;i++) {
            NSColor *c=rgb(i?0xff802d:0xb6ddff);
            NSGradient *g=[[NSGradient alloc] initWithStartingColor:c endingColor:[c colorWithAlphaComponent:0]];
            NSPoint p=NSMakePoint(i?NSMaxX(b):0,-18);
            [g drawFromCenter:p radius:0 toCenter:p radius:i?162:155 options:0];
        }
    }
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    int pitch=dark?9:5;
    for(int y=pitch/2;y<NSHeight(b)*.85;y+=pitch) {
        CGFloat fade=MAX(0,1-y/(NSHeight(b)*.85));
        CGContextSetRGBFillColor(ctx,dark?1:.61,dark?.94:.28,dark?.90:.09,(dark?.11:.12)*fade);
        for(int x=pitch/2;x<NSWidth(b);x+=pitch) {
            if (!dark && x==282) CGContextSetRGBFillColor(ctx,1,1,.91,.32*fade);
            CGContextFillEllipseInRect(ctx,CGRectMake(x-.76,y-.76,1.52,1.52));
        }
    }
    [NSGraphicsContext restoreGraphicsState];
}
static void artwork(NSRect b,int kind,BOOL dark) {
    if(kind==4) {
        [NSGraphicsContext saveGraphicsState];
        NSShadow *shadow=[NSShadow new];
        shadow.shadowColor=[NSColor.blackColor colorWithAlphaComponent:dark?.24:.08];
        shadow.shadowBlurRadius=9;shadow.shadowOffset=NSMakeSize(0,-2);[shadow set];
        fill(b,12,dark?ink(7):[ink(6) colorWithAlphaComponent:.95]);
        [NSGraphicsContext restoreGraphicsState];
        return;
    }
    if(kind==3){sky(b,dark);return;}
    if(kind==1) {
        static NSImage *badge;
        if(!badge) badge=[[NSImage alloc] initWithContentsOfFile:resource(@"Badge.png")];
        [NSGraphicsContext saveGraphicsState];[[NSBezierPath bezierPathWithRoundedRect:b xRadius:NSWidth(b)*.28 yRadius:NSHeight(b)*.28] addClip];
        [badge drawInRect:b fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        [NSGraphicsContext restoreGraphicsState];return;
    }
    if(kind==2){
        CGFloat x=NSMidX(b),y=NSMidY(b);
        CGFloat wave[]={2,7,10,6,15,24,16,12,6,17,27,25,19,6,15,19,11,19,12,10,12,5};
        for(int side=-1;side<=1;side+=2) for(int i=0;i<22;i++){
            CGFloat dy=wave[i];fill(NSMakeRect(x+side*(104-i*5)-1,y-dy/2,2,dy),1,[ink(10) colorWithAlphaComponent:.64]);
        }
        static NSImage *hero;
        if(!hero) hero=[[NSImage alloc] initWithContentsOfFile:resource(@"Hero.png")];
        [NSGraphicsContext saveGraphicsState];NSAffineTransform *t=[NSAffineTransform transform];
        [t translateXBy:x yBy:y];[t rotateByDegrees:-7];[t concat];
        NSShadow *shadow=[NSShadow new];shadow.shadowColor=[rgb(0x123065) colorWithAlphaComponent:.16];shadow.shadowBlurRadius=7;shadow.shadowOffset=NSMakeSize(0,-5);[shadow set];
        [hero drawInRect:NSMakeRect(-64,-43,128,86) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];[NSGraphicsContext restoreGraphicsState];
    }
}
static void gauge(NSRect b,double used,double limit,BOOL paid) {
    int n=NSHeight(b)>12?61:71;
    BOOL over=paid && used>limit;
    double ratio=over?limit/used:MIN(1,used/limit);
    CGFloat pitch=(NSWidth(b)+2)/n;
    NSBezierPath *marks=[NSBezierPath bezierPath];
    for(int i=0;i<n;i++){
        NSRect r=NSMakeRect(b.origin.x+i*pitch,b.origin.y,pitch-2,NSHeight(b));
        if(i<lround(n*ratio)) [marks appendBezierPathWithRoundedRect:r xRadius:1 yRadius:1];
        else fill(r,1,ink(over?21:20));
    }
    [[[NSGradient alloc] initWithStartingColor:rgb(0xff913d) endingColor:rgb(0xff5613)] drawInBezierPath:marks angle:90];
}
static void spark(NSRect b,NSData *values,int tint) {
    const double *p=values.bytes;NSUInteger n=values.length/sizeof(double);if(n<2)return;
    double max=1;for(NSUInteger i=0;i<n;i++) max=MAX(max,p[i]);
    NSBezierPath *path=[NSBezierPath bezierPath];path.lineWidth=1.35;path.lineJoinStyle=NSLineJoinStyleRound;
    for(NSUInteger i=0;i<n;i++){
        NSPoint a=NSMakePoint(b.origin.x+i*NSWidth(b)/(n-1),NSMaxY(b)-1-p[i]*(NSHeight(b)-2)/max);
        if(i==0)[path moveToPoint:a];else [path lineToPoint:a];
    }
    [ink(tint) setStroke];[path stroke];
}

// One backing surface for static ink. Only controls and chart hover need NSViews.
typedef void (^Paint)(BOOL dark);
@interface CloudCanvas : NSView
@property(nonatomic,strong) NSMutableArray<Paint> *strokes;
@property(nonatomic,strong) NSMutableArray<NSAccessibilityElement *> *readouts;
@end
@implementation CloudCanvas
- (BOOL)isFlipped {return YES;}
- (BOOL)isOpaque {return YES;}
- (void)viewDidChangeEffectiveAppearance {[super viewDidChangeEffectiveAppearance];self.needsDisplay=YES;}
- (NSArray *)accessibilityChildren {return [self.readouts arrayByAddingObjectsFromArray:[super accessibilityChildren]?:@[]];}
- (void)paintCanvas:(NSRect)dirty {
    fill(dirty,0,ink(6)); BOOL dark=darkAppearance(self.effectiveAppearance);
    for(Paint block in self.strokes) block(dark);
}
- (void)drawRect:(NSRect)dirty { [self paintCanvas:dirty]; }
// AppKit can allocate large transient graphics surfaces when this entire
// panel changes. Rasterize just the static canvas into one Retina bitmap.
// Keep controls, chart hover and animation layers independently interactive.
- (BOOL)wantsUpdateLayer {return [self.window isKindOfClass:NSPanel.class];}
- (void)updateLayer {
    // Render the canvas at its displayed resolution, including enlargement.
    NSSize size=self.frame.size;
    CGFloat scale=self.window.backingScaleFactor?:1;
    size_t w=ceil(size.width*scale),h=ceil(size.height*scale);
    if(!w || !h)return;
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef bitmap=CGBitmapContextCreate(NULL,w,h,8,0,space,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(space);
    if(!bitmap)return;
    CGContextTranslateCTM(bitmap,0,h);CGContextScaleCTM(bitmap,w/NSWidth(self.bounds),-(CGFloat)h/NSHeight(self.bounds));
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:bitmap flipped:YES];
    [self.effectiveAppearance performAsCurrentDrawingAppearance:^{[self paintCanvas:self.bounds];}];
    [NSGraphicsContext restoreGraphicsState];
    CGImageRef image=CGBitmapContextCreateImage(bitmap);
    CGContextRelease(bitmap);
    self.layer.contents=(__bridge id)image;
    CGImageRelease(image);
}
@end

@interface CloudPlot : NSView
@property(nonatomic,copy) NSData *values;
@property(nonatomic) double peak;
@property(nonatomic) int64_t start, step;
@property(nonatomic) NSInteger hover;
@property(nonatomic,strong) NSTrackingArea *tracking;
- (void)paintSeries;
@end
@implementation CloudPlot
- (BOOL)isFlipped { return YES; }
- (void)setValues:(NSData *)values {
    _values=[values copy];
    const double *data=_values.bytes;
    _peak=1;
    for(NSUInteger i=0;i<_values.length/sizeof(double);i++) _peak=MAX(_peak,data[i]);
}
- (NSPoint)pointAt:(NSInteger)index {
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    CGFloat dx=w/(_values.length/sizeof(double)-1);
    return NSMakePoint(4+index*dx,h-(h-5)*((const double *)_values.bytes)[index]/_peak);
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_tracking) [self removeTrackingArea:_tracking];
    _tracking=[[NSTrackingArea alloc] initWithRect:self.bounds
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)mouseMoved:(NSEvent *)e {
    NSInteger count=_values.length/sizeof(double);
    CGFloat x=[self convertPoint:e.locationInWindow fromView:nil].x;
    NSInteger index=MAX(0,MIN(count-1,lround((x-4)/(NSWidth(self.bounds)-8)*(count-1))));
    if (_hover==index) return;
    _hover=index;
    self.needsDisplay=YES;
}
- (void)mouseEntered:(NSEvent *)e { [self mouseMoved:e]; }
- (void)mouseExited:(NSEvent *)e { _hover=-1; self.needsDisplay=YES; }
- (void)paintSeries {
    NSInteger n=_values.length/sizeof(double);
    if (n<2) return;
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    [NSGraphicsContext saveGraphicsState];
    CGContextTranslateCTM(NSGraphicsContext.currentContext.CGContext,NSMinX(self.frame),NSMinY(self.frame));
    NSRectClip(self.bounds);
    NSBezierPath *grid=[NSBezierPath bezierPath];CGFloat dash[]={3,3};[grid setLineDash:dash count:2 phase:0];
    for (int i=0;i<4;i++){double y=6+(h-6)*i/3;[grid moveToPoint:NSMakePoint(4,y)];[grid lineToPoint:NSMakePoint(w+4,y)];}
    [ink(8) setStroke];grid.lineWidth=.8;[grid stroke];
    NSBezierPath *path=[NSBezierPath bezierPath];
    NSPoint prev=NSZeroPoint;
    CGFloat dx=w/(n-1);
    for (NSInteger i=0;i<n;i++) {
        NSPoint p=[self pointAt:i];
        if (i==0) [path moveToPoint:p];
        else [path curveToPoint:p controlPoint1:NSMakePoint(prev.x+0.36*dx,prev.y) controlPoint2:NSMakePoint(p.x-0.36*dx,p.y)];
        prev=p;
    }
    NSBezierPath *area=[path copy];
    [area lineToPoint:NSMakePoint(w+4,h)]; [area lineToPoint:NSMakePoint(4,h)]; [area closePath];
    [[[NSGradient alloc] initWithStartingColor:[ink(10) colorWithAlphaComponent:0.24]
                                 endingColor:[ink(10) colorWithAlphaComponent:0.02]] drawInBezierPath:area angle:90];
    path.lineWidth=1.8; path.lineJoinStyle=NSLineJoinStyleRound;
    [ink(10) setStroke]; [path stroke];
    [NSGraphicsContext restoreGraphicsState];
}
- (void)drawRect:(NSRect)r {
    const double *data=_values.bytes;
    NSInteger n=_values.length/sizeof(double);
    if(n<2)return;
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    NSInteger active=_hover<0 ? n-1 : MIN(_hover,n-1);
    NSPoint focus=[self pointAt:active];
    if (_hover>=0) {
        segment(NSMakePoint(focus.x,3),NSMakePoint(focus.x,h),1,[ink(2) colorWithAlphaComponent:0.55]);
        static NSDateFormatter *fmt;
        if (!fmt) {fmt=[NSDateFormatter new];
        fmt.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
        fmt.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0];
        fmt.dateFormat=@"MMM d, HH:mm 'UTC'";}
        NSString *time=[fmt stringFromDate:[NSDate dateWithTimeIntervalSince1970:_start+active*_step]];
        NSString *label=[NSString stringWithFormat:@"%@  ·  %.0f req",time,data[active]];
        NSDictionary *attr=@{NSFontAttributeName:[NSFont systemFontOfSize:11 weight:NSFontWeightMedium],NSForegroundColorAttributeName:ink(6)};
        CGFloat width=ceil([label sizeWithAttributes:attr].width)+16;
        CGFloat x=MIN(w+4-width,MAX(4,focus.x-width/2)), y=focus.y<h/2 ? h-24 : 2;
        fill(NSMakeRect(x,y,width,22),6,ink(0));
        [label drawAtPoint:NSMakePoint(x+8,y+4) withAttributes:attr];
    }
    fill(NSMakeRect(focus.x-4,focus.y-4,8,8),4,ink(6));
    fill(NSMakeRect(focus.x-2.8,focus.y-2.8,5.6,5.6),3,ink(10));
}
@end

@interface CloudButton : NSButton
@property(nonatomic) int style;
@property(nonatomic,copy) NSString *inlineIcon;
@property(nonatomic) BOOL leadingIcon,overlayIcon;
@property(nonatomic) BOOL hovered;
@property(nonatomic,strong) NSTrackingArea *tracking;
@end
@implementation CloudButton
- (BOOL)isFlipped { return YES; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_tracking) [self removeTrackingArea:_tracking];
    _tracking=[[NSTrackingArea alloc] initWithRect:self.bounds
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)mouseEntered:(NSEvent *)e { _hovered=YES; self.needsDisplay=YES; }
- (void)mouseExited:(NSEvent *)e { _hovered=NO; self.needsDisplay=YES; }
- (void)drawRect:(NSRect)r {
    BOOL active=self.highlighted || _hovered;
    if (_style==6) {
        BOOL night=darkAppearance(self.effectiveAppearance);
        NSColor *base=night ? rgb(active?0x88edb6:0x64dea3) : rgb(active?0x06663f:0x08784a);
        // Keep the full 28pt click area around the compact 20pt indicator.
        NSRect pill=NSInsetRect(self.bounds,0,4);
        fill(pill,NSHeight(pill)/2,self.enabled?base:ink(15));
        NSColor *fg=self.enabled?(night?rgb(0x07391f):NSColor.whiteColor):ink(3);
        NSDictionary *attrs=@{NSForegroundColorAttributeName:fg,
            NSFontAttributeName:[NSFont systemFontOfSize:11 weight:NSFontWeightSemibold]};
        NSSize size=[self.title sizeWithAttributes:attrs];
        CGFloat x=round((NSWidth(pill)-size.width-17)*.5);
        drawIcon(self.enabled?@"inbox-arrow-down":@"loader",NSMakeRect(x,NSMidY(pill)-7,14,14),self.enabled?(night?6:5):3);
        [self.title drawAtPoint:NSMakePoint(x+17,round(NSMidY(pill)-size.height/2)) withAttributes:attrs];
        return;
    }
    if (_style==1) {
        NSBezierPath *tile=[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:11 yRadius:11];
        [[[NSGradient alloc] initWithStartingColor:rgb(active?0xec5d0e:0xff7726) endingColor:rgb(self.enabled?0xdf4f08:0xa25631)] drawInBezierPath:tile angle:90];
    } else if (_style==2 || active) {
        fill(self.bounds,7,_style==5 ? [ink(1) colorWithAlphaComponent:0.09] : ink(active ? 8 : 7));
    }
    if (_style==5 || self.overlayIcon) return;
    if (self.image) { [super drawRect:r]; return; }
    NSColor *color=ink(_style==1?5:_style==3?2:_style==4?4:0);
    NSDictionary *a=@{NSFontAttributeName:[NSFont systemFontOfSize:_style==1?14:12 weight:NSFontWeightSemibold],
        NSForegroundColorAttributeName:color};
    NSSize size=[self.title sizeWithAttributes:a];
    CGFloat x=round((NSWidth(self.bounds)-size.width)/2);
    if(self.inlineIcon){
        x=self.leadingIcon?8:NSWidth(self.bounds)-size.width-27;
        drawIcon(self.inlineIcon,NSMakeRect(self.leadingIcon?x:x+size.width+5,7,14,14),_style==4?4:_style==3?2:0);
        if([self.inlineIcon isEqual:@"github"]) drawIcon(@"arrow-up-right",NSMakeRect(x+size.width+23,8,12,12),1);
        if(self.leadingIcon)x+=19;
    }
    [self.title drawAtPoint:NSMakePoint(x,round((NSHeight(self.bounds)-size.height)/2)) withAttributes:a];
}
@end

@interface CloudSegments : NSSegmentedControl
@property NSInteger initialIndex;
@property(nonatomic) CGFloat position;
@property BOOL sliding;
- (void)slideFrom:(NSInteger)index;
@end
@implementation CloudSegments
+ (id)defaultAnimationForKey:(NSString *)key {
    if([key isEqual:@"position"])return [CABasicAnimation animation];
    return [super defaultAnimationForKey:key];
}
- (void)setPosition:(CGFloat)value { _position=value; self.needsDisplay=YES; }
- (void)slideFrom:(NSInteger)index {
    _sliding=YES;self.position=index;
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
        ctx.duration=.18;ctx.timingFunction=[CAMediaTimingFunction functionWithControlPoints:.23 :1 :.32 :1];
        self.animator.position=self.selectedSegment;
    } completionHandler:^{self.sliding=NO;self.needsDisplay=YES;}];
}
- (void)drawRect:(NSRect)dirty {
    NSRect b=self.bounds;
    fill(b,9,ink(7));
    CGFloat w=(NSWidth(b)-4)/self.segmentCount;
    CGFloat index=_sliding?_position:self.selectedSegment;
    fill(NSMakeRect(2+index*w,2,w,NSHeight(b)-4),7,darkAppearance(self.effectiveAppearance)?rgb(0x494546):ink(6));
    for(NSInteger i=0;i<self.segmentCount;i++) {
        BOOL selected=i==self.selectedSegment;
        NSString *label=[self labelForSegment:i];
        NSDictionary *a=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:selected?NSFontWeightSemibold:NSFontWeightMedium],NSForegroundColorAttributeName:ink(selected?0:1)};
        NSSize size=[label sizeWithAttributes:a];
        [label drawAtPoint:NSMakePoint(round(2+i*w+(w-size.width)/2),round((NSHeight(b)-size.height)/2)) withAttributes:a];
    }
}
@end
