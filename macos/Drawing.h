#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <IOSurface/IOSurface.h>

static NSString *string(const void *bytes,size_t n) {
    return [[NSString alloc] initWithBytes:bytes length:n encoding:NSUTF8StringEncoding] ?: @"";
}
static BOOL isHex32(NSString *s) {
    if(s.length!=32)return NO;
    for(NSUInteger i=0;i<32;i++){
        unichar c=[s characterAtIndex:i];
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return NO;
    }
    return YES;
}
static CGColorSpaceRef srgbSpace(void) {
    static CGColorSpaceRef space;
    if(!space)space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    return space;
}
static void drawLinear(CGContextRef ctx,CGPoint a,CGPoint b,const CGFloat *rgba) {
    CGGradientRef g=CGGradientCreateWithColorComponents(srgbSpace(),rgba,NULL,2);
    CGContextDrawLinearGradient(ctx,g,a,b,0);
    CGGradientRelease(g);
}
static NSFont *typeface(CGFloat size,int style) {
    static NSMutableDictionary<NSNumber *,NSFont *> *fonts;
    if(!fonts)fonts=[NSMutableDictionary dictionaryWithCapacity:32];
    NSNumber *key=@((NSInteger)llround(size*10)*8+style);
    NSFont *font=fonts[key];
    if(!font){
        NSFontWeight weight=style==1||style==3?NSFontWeightSemibold:style==4?NSFontWeightBold:style==5?NSFontWeightMedium:NSFontWeightRegular;
        font=(style>=2&&style<=4)?[NSFont monospacedDigitSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
        if(style==4)font=[NSFont fontWithDescriptor:[font.fontDescriptor fontDescriptorWithDesign:NSFontDescriptorSystemDesignRounded] size:size]?:font;
        fonts[key]=font;
    }
    return font;
}
static NSParagraphStyle *paraStyle(int align) {
    static NSParagraphStyle *styles[3];
    int i=align==1?1:align==2?2:0;
    if(!styles[i]){
        NSMutableParagraphStyle *p=[NSMutableParagraphStyle new];
        p.lineBreakMode=NSLineBreakByTruncatingTail;
        p.alignment=i==1?NSTextAlignmentCenter:i==2?NSTextAlignmentRight:NSTextAlignmentLeft;
        styles[i]=[p copy];
    }
    return styles[i];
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
static CGImageRef glyphMask(NSString *name,size_t px) {
    static NSMutableDictionary<NSString *,id> *masks;
    if(!masks)masks=[NSMutableDictionary dictionaryWithCapacity:64];
    NSString *key=[NSString stringWithFormat:@"%@#%zu",name,px];
    id cached=masks[key];
    if(cached)return (__bridge CGImageRef)cached;
    NSImage *im=glyph(name);
    if(!im || !px)return NULL;
    CGContextRef ctx=CGBitmapContextCreate(NULL,px,px,8,px*4,srgbSpace(),kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
    if(!ctx)return NULL;
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO];
    [im drawInRect:NSMakeRect(0,0,px,px) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
    [NSGraphicsContext restoreGraphicsState];
    CGImageRef mask=CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    if(mask){
        masks[key]=(__bridge id)mask;
        CGImageRelease(mask);
        return (__bridge CGImageRef)masks[key];
    }
    return NULL;
}
static void drawIcon(NSString *name,NSRect b,int tint) {
    if([name hasPrefix:@"cloudflare"]){
        [glyph(name) drawInRect:b fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        return;
    }
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGAffineTransform ctm=CGContextGetCTM(ctx);
    CGFloat scale=MAX(1.0,hypot(ctm.a,ctm.b));
    size_t px=(size_t)ceil(MAX(NSWidth(b),NSHeight(b))*scale);
    CGImageRef mask=glyphMask(name,MIN(px,128));
    if(!mask)return;
    CGContextSaveGState(ctx);
    CGRect box=b;
    if(NSGraphicsContext.currentContext.isFlipped){
        CGContextTranslateCTM(ctx,NSMinX(b),NSMaxY(b));
        CGContextScaleCTM(ctx,1,-1);
        box=CGRectMake(0,0,NSWidth(b),NSHeight(b));
    }
    CGContextClipToMask(ctx,box,mask);
    CGContextSetFillColorWithColor(ctx,ink(tint).CGColor);
    CGContextFillRect(ctx,box);
    CGContextRestoreGState(ctx);
}
static NSImage *tintedGlyph(NSString *name,CGFloat size,int tint) {
    static NSMutableDictionary<NSString *,NSImage *> *cache;
    if(!cache)cache=[NSMutableDictionary dictionaryWithCapacity:32];
    NSString *key=[NSString stringWithFormat:@"%@#%.0f#%d",name,size,tint];
    NSImage *im=cache[key];
    if(!im){
        im=[NSImage imageWithSize:NSMakeSize(size,size) flipped:YES drawingHandler:^BOOL(NSRect r){
            drawIcon(name,r,tint);
            return YES;
        }];
        cache[key]=im;
    }
    return im;
}
static void sky(NSRect b,BOOL dark) {
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx,b);
    const CGFloat dayBg[]={1.,233./255.,213./255.,1., 1.,1.,1.,1.};
    const CGFloat nightBg[]={28./255.,25./255.,24./255.,1., 23./255.,22./255.,22./255.,1.};
    drawLinear(ctx,CGPointMake(0,NSMinY(b)),CGPointMake(0,NSMaxY(b)),dark?nightBg:dayBg);
    if (!dark) {
        const CGFloat c0[]={182./255.,221./255.,1.,1., 182./255.,221./255.,1.,0.};
        const CGFloat c1[]={1.,128./255.,45./255.,1., 1.,128./255.,45./255.,0.};
        for (int i=0;i<2;i++) {
            CGGradientRef g=CGGradientCreateWithColorComponents(srgbSpace(),i?c1:c0,NULL,2);
            CGPoint p=CGPointMake(i?NSMaxX(b):0,-18);
            CGContextDrawRadialGradient(ctx,g,p,0,p,i?162:155,0);
            CGGradientRelease(g);
        }
    }
    int pitch=dark?9:5;
    CGFloat lim=NSHeight(b)*.85, maxW=NSWidth(b);
    for(int y=pitch/2;y<lim;y+=pitch) {
        CGFloat fade=MAX(0,1-y/lim);
        CGContextSetRGBFillColor(ctx,dark?1:.61,dark?.94:.28,dark?.90:.09,(dark?.11:.12)*fade);
        for(int x=pitch/2;x<maxW;x+=pitch) {
            if (!dark && x==282) {
                CGContextFillPath(ctx);
                CGContextSetRGBFillColor(ctx,1,1,.91,.32*fade);
            }
            CGContextAddEllipseInRect(ctx,CGRectMake(x-.76,y-.76,1.52,1.52));
        }
        CGContextFillPath(ctx);
    }
    CGContextRestoreGState(ctx);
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
    long split=lround(n*ratio);
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGMutablePathRef marks=CGPathCreateMutable(), rest=CGPathCreateMutable();
    for(int i=0;i<n;i++){
        CGRect r=CGRectMake(b.origin.x+i*pitch,b.origin.y,pitch-2,NSHeight(b));
        CGPathAddRoundedRect(i<split?marks:rest,NULL,r,1,1);
    }
    if(!CGPathIsEmpty(rest)){
        CGContextAddPath(ctx,rest);
        CGContextSetFillColorWithColor(ctx,ink(over?21:20).CGColor);
        CGContextFillPath(ctx);
    }
    if(!CGPathIsEmpty(marks)){
        CGContextSaveGState(ctx);
        CGContextAddPath(ctx,marks);CGContextClip(ctx);
        const CGFloat cols[]={1.,145./255.,61./255.,1., 1.,86./255.,19./255.,1.};
        drawLinear(ctx,CGPointMake(0,NSMinY(b)),CGPointMake(0,NSMaxY(b)),cols);
        CGContextRestoreGState(ctx);
    }
    CGPathRelease(marks);CGPathRelease(rest);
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
    // Render the static canvas directly into a zero-copy IOSurface so resizing
    // and dismissal return backing memory straight to the kernel.
    NSSize size=[self convertRect:self.bounds toView:nil].size;
    CGFloat scale=self.window.backingScaleFactor?:1;
    size_t w=ceil(size.width*scale),h=ceil(size.height*scale);
    if(!w || !h)return;
    size_t bpr=((w*4)+63)&~63ULL;
    IOSurfaceRef surf=IOSurfaceCreate((__bridge CFDictionaryRef)@{
        (id)kIOSurfaceWidth:@(w),(id)kIOSurfaceHeight:@(h),
        (id)kIOSurfaceBytesPerElement:@4,(id)kIOSurfaceBytesPerRow:@(bpr),
        (id)kIOSurfaceAllocSize:@(bpr*h),(id)kIOSurfacePixelFormat:@((uint32_t)'BGRA')});
    if(!surf)return;
    IOSurfaceSetValue(surf,kIOSurfaceColorSpace,kCGColorSpaceSRGB);
    IOSurfaceLock(surf,0,NULL);
    CGContextRef bitmap=CGBitmapContextCreate(IOSurfaceGetBaseAddress(surf),w,h,8,bpr,srgbSpace(),
        kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
    if(bitmap){
        CGContextTranslateCTM(bitmap,0,h);CGContextScaleCTM(bitmap,w/NSWidth(self.bounds),-(CGFloat)h/NSHeight(self.bounds));
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:bitmap flipped:YES];
        [self.effectiveAppearance performAsCurrentDrawingAppearance:^{[self paintCanvas:self.bounds];}];
        [NSGraphicsContext restoreGraphicsState];
        CGContextRelease(bitmap);
    }
    IOSurfaceUnlock(surf,0,NULL);
    self.layer.contents=(__bridge id)surf;
    CFRelease(surf);
}
@end

@interface CloudPlot : NSView
@property(nonatomic,copy) NSData *values;
@property(nonatomic) double peak;
@property(nonatomic) int64_t start, step;
@property(nonatomic) NSInteger hover, metric;
@property(nonatomic,weak) NSView *seriesView;
@property(nonatomic,strong) NSTrackingArea *tracking;
- (void)paintSeries;
@end
@implementation CloudPlot
- (BOOL)isFlipped { return YES; }
- (void)setValues:(NSData *)values {
    _values=[values copy];
    const double *data=_values.bytes;
    _peak=0;
    for(NSUInteger i=0;i<_values.length/sizeof(double);i++) _peak=MAX(_peak,data[i]);
    if(_peak<=0)_peak=1;
}
- (NSPoint)pointAt:(NSInteger)index {
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    CGFloat dx=w/(_values.length/sizeof(double)-1);
    return NSMakePoint(4+index*dx,h-(h-5)*((const double *)_values.bytes)[index]/_peak);
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_tracking) return;
    _tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)mouseMoved:(NSEvent *)e {
    NSInteger count=_values.length/sizeof(double);
    if (count<2) return;
    CGFloat x=[self convertPoint:e.locationInWindow fromView:nil].x;
    NSInteger index=MAX(0,MIN(count-1,lround((x-4)/(NSWidth(self.bounds)-8)*(count-1))));
    if (_hover==index) return;
    _hover=index;
    self.needsDisplay=YES;
}
- (void)mouseEntered:(NSEvent *)e { [self mouseMoved:e]; }
- (void)mouseExited:(NSEvent *)e { _hover=-1; self.needsDisplay=YES; }
- (CGFloat)buildSeries:(CGMutablePathRef)path area:(CGMutablePathRef)area dots:(CGMutablePathRef)dots {
    NSInteger n=_values.length/sizeof(double);
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8,minY=h;
    if (n<2) return minY;
    CGPoint prev=CGPointZero;
    CGFloat dx=w/(n-1);
    const double *data=_values.bytes;
    // Empty timing buckets must not suggest a zero latency or bridge a gap.
    for(NSInteger i=0;i<n;i++){
        if(data[i]<0)continue;
        CGPoint p=[self pointAt:i];
        if(p.y<minY)minY=p.y;
        BOOL first=i==0 || data[i-1]<0;
        BOOL last=i==n-1 || data[i+1]<0;
        if(first){
            CGPathMoveToPoint(path,NULL,p.x,p.y);
            CGPathMoveToPoint(area,NULL,p.x,h);CGPathAddLineToPoint(area,NULL,p.x,p.y);
            if(last)CGPathAddEllipseInRect(dots,NULL,CGRectMake(p.x-1.6,p.y-1.6,3.2,3.2));
        }else{
            CGPathAddCurveToPoint(path,NULL,prev.x+0.36*dx,prev.y,p.x-0.36*dx,p.y,p.x,p.y);
            CGPathAddCurveToPoint(area,NULL,prev.x+0.36*dx,prev.y,p.x-0.36*dx,p.y,p.x,p.y);
        }
        if(last){CGPathAddLineToPoint(area,NULL,p.x,h);CGPathCloseSubpath(area);}
        prev=p;
    }
    return minY;
}
- (void)paintSeries {
    NSInteger n=_values.length/sizeof(double);
    if (n<2) return;
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    if(!_seriesView)CGContextTranslateCTM(ctx,NSMinX(self.frame),NSMinY(self.frame));
    CGContextClipToRect(ctx,self.bounds);
    CGFloat dash[]={3,3};
    CGContextSetLineDash(ctx,0,dash,2);CGContextSetLineWidth(ctx,.8);
    CGContextSetStrokeColorWithColor(ctx,ink(8).CGColor);
    for (int i=0;i<4;i++){CGFloat y=6+(h-6)*i/3;CGContextMoveToPoint(ctx,4,y);CGContextAddLineToPoint(ctx,w+4,y);}
    CGContextStrokePath(ctx);CGContextSetLineDash(ctx,0,NULL,0);
    CGMutablePathRef path=CGPathCreateMutable(),area=CGPathCreateMutable(),dots=CGPathCreateMutable();
    CGFloat minY=[self buildSeries:path area:area dots:dots];
    CGColorRef accent=ink(10).CGColor;
    if(!CGPathIsEmpty(area)){
        CGContextSaveGState(ctx);
        CGContextAddPath(ctx,area);CGContextClip(ctx);
        const CGFloat *c=CGColorGetComponents(accent);
        CGFloat cols[]={c[0],c[1],c[2],0.24, c[0],c[1],c[2],0.02};
        drawLinear(ctx,CGPointMake(0,minY),CGPointMake(0,h),cols);
        CGContextRestoreGState(ctx);
    }
    if(!CGPathIsEmpty(dots)){
        CGContextAddPath(ctx,dots);CGContextSetFillColorWithColor(ctx,accent);CGContextFillPath(ctx);
    }
    CGContextAddPath(ctx,path);CGContextSetLineWidth(ctx,1.8);CGContextSetLineJoin(ctx,kCGLineJoinRound);
    CGContextSetStrokeColorWithColor(ctx,accent);CGContextStrokePath(ctx);
    CGPathRelease(path);CGPathRelease(area);CGPathRelease(dots);
    CGContextRestoreGState(ctx);
}
- (void)drawRect:(NSRect)r {
    (void)r;
    const double *data=_values.bytes;
    NSInteger n=_values.length/sizeof(double);
    if(n<2)return;
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    NSInteger active=_hover<0 ? n-1 : MIN(_hover,n-1);
    if(_hover<0)while(active>0 && data[active]<0)active--;
    NSPoint focus=[self pointAt:active];
    if(data[active]<0)focus.y=h;

    if (_hover>=0) {
        segment(NSMakePoint(focus.x,3),NSMakePoint(focus.x,h),1,[ink(2) colorWithAlphaComponent:0.55]);
        static NSDateFormatter *fmt;
        if (!fmt) {fmt=[NSDateFormatter new];
        fmt.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
        fmt.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0];
        fmt.dateFormat=@"MMM d, HH:mm 'UTC'";}
        NSString *time=[fmt stringFromDate:[NSDate dateWithTimeIntervalSince1970:_start+active*_step]];
        NSString *value;
        if(data[active]<0)value=@"No samples";
        else if(_metric==1)value=data[active]>0 && data[active]<.01?@"<0.01%":[NSString stringWithFormat:@"%.2f%%",data[active]];
        else if(_metric>=2)value=[NSString stringWithFormat:@"%.3f ms",data[active]];
        else value=[NSString stringWithFormat:@"%.0f req",data[active]];
        NSString *label=[NSString stringWithFormat:@"%@  ·  %@",time,value];
        NSDictionary *attr=@{NSFontAttributeName:typeface(11,5),NSForegroundColorAttributeName:ink(6)};
        CGFloat width=ceil([label sizeWithAttributes:attr].width)+16;
        CGFloat x=MAX(4,MIN(w+4-width,focus.x-width/2)), y=focus.y<h/2 ? h-24 : 2;
        fill(NSMakeRect(x,y,width,22),6,ink(0));
        [label drawAtPoint:NSMakePoint(x+8,y+4) withAttributes:attr];
    }
    if(data[active]<0)return;
    fill(NSMakeRect(focus.x-4,focus.y-4,8,8),4,ink(6));
    fill(NSMakeRect(focus.x-2.8,focus.y-2.8,5.6,5.6),3,ink(10));
}
@end

// Keep interactive series in GPU vector layers beneath the hover overlay.
// Changing the selection never allocates a bitmap or repaints the dashboard.
@interface CloudSeries : NSView
@property(nonatomic,weak) CloudPlot *plot;
@property(nonatomic,strong) CAShapeLayer *gridLayer,*lineLayer,*maskLayer,*dotLayer;
@property(nonatomic,strong) CAGradientLayer *fillLayer;
@end
@implementation CloudSeries
- (BOOL)isFlipped {return YES;}
- (BOOL)isOpaque {return YES;}
- (BOOL)wantsUpdateLayer {return [self.window isKindOfClass:NSPanel.class];}
- (void)viewDidChangeEffectiveAppearance {[super viewDidChangeEffectiveAppearance];self.needsDisplay=YES;}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    fill(self.bounds,0,ink(6));
    [_plot paintSeries];
}
- (void)updateLayer {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    CGRect b=self.bounds;
    CGFloat zoom=NSWidth(b)>0?NSWidth([self convertRect:b toView:nil])/NSWidth(b):1;
    CGFloat scale=(self.window.backingScaleFactor?:2)*MAX(1,zoom);
    if(!_gridLayer){
        self.layer.geometryFlipped=YES;
        _gridLayer=[CAShapeLayer layer];_gridLayer.fillColor=nil;_gridLayer.lineWidth=.8;_gridLayer.lineDashPattern=@[@3,@3];
        _fillLayer=[CAGradientLayer layer];
        _maskLayer=[CAShapeLayer layer];_fillLayer.mask=_maskLayer;
        _lineLayer=[CAShapeLayer layer];_lineLayer.fillColor=nil;_lineLayer.lineWidth=1.8;_lineLayer.lineJoin=kCALineJoinRound;
        _dotLayer=[CAShapeLayer layer];
        for(CALayer *l in @[_gridLayer,_fillLayer,_lineLayer,_dotLayer])[self.layer addSublayer:l];
    }
    for(CALayer *l in @[_gridLayer,_fillLayer,_maskLayer,_lineLayer,_dotLayer]){
        l.frame=b;l.contentsScale=scale;
    }
    [self.effectiveAppearance performAsCurrentDrawingAppearance:^{
        self.layer.backgroundColor=ink(6).CGColor;
        _gridLayer.strokeColor=ink(8).CGColor;
        CGColorRef accent=ink(10).CGColor;
        _lineLayer.strokeColor=accent;_dotLayer.fillColor=accent;
        _fillLayer.colors=@[(__bridge id)[ink(10) colorWithAlphaComponent:0.24].CGColor,
                            (__bridge id)[ink(10) colorWithAlphaComponent:0.02].CGColor];
    }];
    CGFloat h=NSHeight(b)-5,w=NSWidth(b)-8;
    CGMutablePathRef grid=CGPathCreateMutable();
    for(int i=0;i<4;i++){CGFloat y=6+(h-6)*i/3;CGPathMoveToPoint(grid,NULL,4,y);CGPathAddLineToPoint(grid,NULL,w+4,y);}
    _gridLayer.path=grid;CGPathRelease(grid);
    CGMutablePathRef path=CGPathCreateMutable(),area=CGPathCreateMutable(),dots=CGPathCreateMutable();
    CGFloat minY=[_plot buildSeries:path area:area dots:dots];
    _fillLayer.startPoint=CGPointMake(.5,h>0?minY/h:0);
    _fillLayer.endPoint=CGPointMake(.5,1);
    _lineLayer.path=path;_maskLayer.path=area;_dotLayer.path=dots;
    CGPathRelease(path);CGPathRelease(area);CGPathRelease(dots);
    [CATransaction commit];
}
@end

@interface CloudButton : NSButton
@property(nonatomic) NSRect metricMarker;
@property(nonatomic) BOOL metricSelected;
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
    if (_tracking) return;
    _tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)mouseEntered:(NSEvent *)e { (void)e; _hovered=YES; self.needsDisplay=YES; }
- (void)mouseExited:(NSEvent *)e { (void)e; _hovered=NO; self.needsDisplay=YES; }
- (void)drawRect:(NSRect)r {
    BOOL active=self.highlighted || _hovered;
    if (_style==6) {
        BOOL night=darkAppearance(self.effectiveAppearance);
        NSColor *base=night ? rgb(active?0x88edb6:0x64dea3) : rgb(active?0x06663f:0x08784a);
        // Keep the full 28pt click area around the compact 20pt indicator.
        NSRect pill=NSInsetRect(self.bounds,0,4);
        fill(pill,NSHeight(pill)/2,self.enabled?base:ink(15));
        NSColor *fg=self.enabled?(night?rgb(0x07391f):NSColor.whiteColor):ink(3);
        NSDictionary *attrs=@{NSForegroundColorAttributeName:fg,NSFontAttributeName:typeface(11,1)};
        NSSize size=[self.title sizeWithAttributes:attrs];
        CGFloat x=round((NSWidth(pill)-size.width-17)*.5);
        drawIcon(self.enabled?@"inbox-arrow-down":@"loader",NSMakeRect(x,NSMidY(pill)-7,14,14),self.enabled?(night?6:5):3);
        [self.title drawAtPoint:NSMakePoint(x+17,round(NSMidY(pill)-size.height/2)) withAttributes:attrs];
        return;
    }
    if (_style==1) {
        CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
        CGContextSaveGState(ctx);
        CGPathRef tile=CGPathCreateWithRoundedRect(self.bounds,11,11,NULL);
        CGContextAddPath(ctx,tile);CGContextClip(ctx);CGPathRelease(tile);
        CGFloat cols[]={active?236./255.:1., active?93./255.:119./255., active?14./255.:38./255., 1.,
            self.enabled?223./255.:162./255., self.enabled?79./255.:86./255., self.enabled?8./255.:49./255., 1.};
        drawLinear(ctx,CGPointMake(0,0),CGPointMake(0,NSHeight(self.bounds)),cols);
        CGContextRestoreGState(ctx);
    } else if (_style==2 || active) {
        fill(self.bounds,7,_style==5 ? [ink(1) colorWithAlphaComponent:0.09] : ink(active ? 8 : 7));
    }
    if (_metricSelected)fill(_metricMarker,3,ink(10));
    if (_style==5 || self.overlayIcon) return;
    if (self.image) { [super drawRect:r]; return; }
    NSColor *color=ink(_style==1?5:_style==3?2:_style==4?4:0);
    NSDictionary *a=@{NSFontAttributeName:typeface(_style==1?14:12,1),NSForegroundColorAttributeName:color};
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
        NSDictionary *a=@{NSFontAttributeName:typeface(w<56?10:w<75?11:12,selected?1:5),NSForegroundColorAttributeName:ink(selected?0:1)};
        NSSize size=[label sizeWithAttributes:a];
        [label drawAtPoint:NSMakePoint(round(2+i*w+(w-size.width)/2),round((NSHeight(b)-size.height)/2)) withAttributes:a];
    }
}
@end
