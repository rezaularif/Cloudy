#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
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
static CGFloat fontBaseline(int size,int style) {
    static NSMutableDictionary<NSNumber *,NSNumber *> *baselines;
    static NSLayoutManager *lm;
    if(!baselines){baselines=[NSMutableDictionary dictionaryWithCapacity:32];lm=[NSLayoutManager new];}
    NSNumber *key=@(size*8+style);
    NSNumber *val=baselines[key];
    if(!val){
        val=@([lm defaultBaselineOffsetForFont:typeface(size,style)]);
        baselines[key]=val;
    }
    return val.doubleValue;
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
static const unsigned kDayColors[]={0x17243b,0x536681,0x2765bb,0x087955,0xc43e2a,0xffffff,0xffffff,
    0xf0f3f7,0xe1e7ef,0xffeddd,0xff6217,0x4279ee,0x915cdb,0x6b7890,0xe9f1ff,0xe3f7f1,0xf3ebff,0xb44c0e,
    0xffefe3,0xf8fafc,0xd6dee8,0xe95455};
static const unsigned kNightColors[]={0xf5efec,0xbfb9b7,0x90bbff,0x65dbac,0xff9687,0xffffff,0x171616,
    0x292727,0x322f2f,0x38251b,0xff7933,0x91b4ff,0xc6a0fa,0xa29d9d,0x223049,0x153a32,0x332549,0xffad79,
    0x412a1f,0x1e1d1d,0x413e3d,0xff7872};
enum { kInkCount = sizeof(kDayColors)/sizeof(*kDayColors) };
static CGColorRef inkCG(int i,BOOL dark) {
    static CGColorRef dayCG[kInkCount], nightCG[kInkCount];
    if(i<0 || i>=kInkCount) i=0;
    CGColorRef *slot=dark?&nightCG[i]:&dayCG[i];
    if(!*slot) {
        unsigned n=dark?kNightColors[i]:kDayColors[i];
        CGFloat c[4]={(n>>16)/255.0,((n>>8)&255)/255.0,(n&255)/255.0,1.0};
        *slot=CGColorCreate(srgbSpace(),c);
    }
    return *slot;
}
static NSColor *ink(int i) {
    static NSColor *palette[kInkCount];
    if(i<0 || i>=kInkCount) i=0;
    if(!palette[i]) {
        NSColor *d=rgb(kDayColors[i]), *n=rgb(kNightColors[i]);
        palette[i]=[NSColor colorWithName:nil dynamicProvider:^NSColor *(NSAppearance *a) { return darkAppearance(a)?n:d; }];
    }
    return palette[i];
}
static NSDictionary *ctAttrs(int size,int style,int tint,BOOL dark) {
    static NSMutableDictionary<NSNumber *,NSDictionary *> *cache;
    if(!cache)cache=[NSMutableDictionary dictionaryWithCapacity:64];
    NSNumber *key=@(((size*8+style)*kInkCount+tint)*2+(dark?1:0));
    NSDictionary *attrs=cache[key];
    if(!attrs){
        attrs=@{(id)kCTFontAttributeName:typeface(size,style),
                (id)kCTForegroundColorAttributeName:(__bridge id)inkCG(tint,dark)};
        cache[key]=attrs;
    }
    return attrs;
}
static CTLineRef ellipsisLine(int size,int style,int tint,BOOL dark) {
    static NSMutableDictionary<NSNumber *,id> *cache;
    if(!cache)cache=[NSMutableDictionary dictionaryWithCapacity:32];
    NSNumber *key=@(((size*8+style)*kInkCount+tint)*2+(dark?1:0));
    id cached=cache[key];
    if(cached)return (__bridge CTLineRef)cached;
    NSAttributedString *as=[[NSAttributedString alloc] initWithString:@"\u2026" attributes:ctAttrs(size,style,tint,dark)];
    CTLineRef line=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)as);
    if(line){
        cache[key]=(__bridge id)line;
        CFRelease(line);
        return (__bridge CTLineRef)cache[key];
    }
    return NULL;
}
@interface CachedLine : NSObject {
@public
    CTLineRef line;
    CGFloat width;
}
@end
@implementation CachedLine
- (void)dealloc { if(line)CFRelease(line); }
@end
static NSMutableDictionary<NSNumber *,NSMutableDictionary<NSString *,CachedLine *> *> *ctLineCache;
static NSUInteger ctLineCount;
static CachedLine *cachedLineFor(NSString *text,int size,int style,int tint,BOOL dark) {
    if(!ctLineCache)ctLineCache=[NSMutableDictionary dictionaryWithCapacity:32];
    NSNumber *styleKey=@(((size*8+style)*kInkCount+tint)*2+(dark?1:0));
    NSMutableDictionary<NSString *,CachedLine *> *bucket=ctLineCache[styleKey];
    CachedLine *entry=bucket[text];
    if(entry)return entry;
    NSAttributedString *as=[[NSAttributedString alloc] initWithString:text attributes:ctAttrs(size,style,tint,dark)];
    CTLineRef line=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)as);
    if(!line)return nil;
    if(ctLineCount>=128){[ctLineCache removeAllObjects];ctLineCount=0;bucket=nil;}
    if(!bucket){bucket=[NSMutableDictionary dictionaryWithCapacity:16];ctLineCache[styleKey]=bucket;}
    entry=[CachedLine new];
    entry->line=line;
    entry->width=CTLineGetTypographicBounds(line,NULL,NULL,NULL);
    bucket[text]=entry;
    ctLineCount++;
    return entry;
}
static CGFloat measureLabelWidth(NSString *text,int size,int style) {
    CachedLine *entry=cachedLineFor(text,size,style,0,NO);
    return entry?entry->width:0;
}
static void drawLabelCT(CGContextRef ctx,NSString *text,CGRect r,int size,int style,int tint,int align,BOOL dark,BOOL fits) {
    CachedLine *entry=cachedLineFor(text,size,style,tint,dark);
    if(!entry)return;
    CGFloat baseline=r.origin.y+fontBaseline(size,style);
    if(fits && align==0){
        CGContextSetTextPosition(ctx,r.origin.x,baseline);
        CTLineDraw(entry->line,ctx);
        return;
    }
    double lineW=entry->width;
    CTLineRef drawLine=entry->line;
    if(lineW>r.size.width){
        CTLineRef tok=ellipsisLine(size,style,tint,dark);
        CTLineRef trunc=tok?CTLineCreateTruncatedLine(entry->line,r.size.width,kCTLineTruncationEnd,tok):NULL;
        if(trunc){
            drawLine=trunc;
            lineW=CTLineGetTypographicBounds(drawLine,NULL,NULL,NULL);
        }
    }
    CGFloat x=r.origin.x;
    if(align==1)x+=(r.size.width-lineW)*0.5;
    else if(align==2)x+=(r.size.width-lineW);
    if(lineW>r.size.width){
        CGContextSaveGState(ctx);
        CGContextClipToRect(ctx,r);
        CGContextSetTextPosition(ctx,x,baseline);
        CTLineDraw(drawLine,ctx);
        CGContextRestoreGState(ctx);
    }else{
        CGContextSetTextPosition(ctx,x,baseline);
        CTLineDraw(drawLine,ctx);
    }
    if(drawLine!=entry->line)CFRelease(drawLine);
}
static void fillCG(CGContextRef ctx,CGRect rect,CGFloat radius,CGColorRef c) {
    CGContextSetFillColorWithColor(ctx,c);
    if(radius<=0)CGContextFillRect(ctx,rect);
    else if(rect.size.width==rect.size.height && radius*2>=rect.size.width)CGContextFillEllipseInRect(ctx,rect);
    else{
        CGFloat r=MIN(radius,MIN(rect.size.width,rect.size.height)*0.5);
        CGPathRef p=CGPathCreateWithRoundedRect(rect,r,r,NULL);
        CGContextAddPath(ctx,p);CGContextFillPath(ctx);CGPathRelease(p);
    }
}
static void fill(NSRect rect,CGFloat radius,NSColor *c) {
    fillCG(NSGraphicsContext.currentContext.CGContext,rect,radius,c.CGColor);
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
    if(!masks)masks=[NSMutableDictionary dictionaryWithCapacity:48];
    NSString *key=[NSString stringWithFormat:@"%@#%zu",name,px];
    id cached=masks[key];
    if(cached)return (__bridge CGImageRef)cached;
    if(masks.count>=48)[masks removeAllObjects];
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
static NSMutableDictionary<NSNumber *,NSMutableDictionary<NSString *,id> *> *tintedIconCache;
static CGFloat tintedIconScale;
static CGImageRef fullColorIconCG(NSString *name,size_t pw,size_t ph) {
    if(!tintedIconCache)tintedIconCache=[NSMutableDictionary dictionaryWithCapacity:16];
    NSNumber *bucketKey=@(-((NSInteger)pw*256+(NSInteger)ph));
    NSMutableDictionary<NSString *,id> *bucket=tintedIconCache[bucketKey];
    id cached=bucket[name];
    if(cached)return (__bridge CGImageRef)cached;
    NSImage *im=glyph(name);
    if(!im || !pw || !ph)return NULL;
    CGContextRef ctx=CGBitmapContextCreate(NULL,pw,ph,8,pw*4,srgbSpace(),kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
    if(!ctx)return NULL;
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO];
    [im drawInRect:NSMakeRect(0,0,pw,ph) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
    [NSGraphicsContext restoreGraphicsState];
    CGImageRef img=CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    if(img){
        if(!bucket){bucket=[NSMutableDictionary dictionaryWithCapacity:4];tintedIconCache[bucketKey]=bucket;}
        bucket[name]=(__bridge id)img;
        CGImageRelease(img);
        return (__bridge CGImageRef)bucket[name];
    }
    return NULL;
}
static CGImageRef tintedIconCG(NSString *name,size_t px,int tint,BOOL dark) {
    if(!tintedIconCache)tintedIconCache=[NSMutableDictionary dictionaryWithCapacity:16];
    NSNumber *bucketKey=@(((NSInteger)px*kInkCount+tint)*2+(dark?1:0));
    NSMutableDictionary<NSString *,id> *bucket=tintedIconCache[bucketKey];
    id cached=bucket[name];
    if(cached)return (__bridge CGImageRef)cached;
    CGImageRef mask=glyphMask(name,px);
    if(!mask)return NULL;
    CGContextRef ctx=CGBitmapContextCreate(NULL,px,px,8,px*4,srgbSpace(),kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
    if(!ctx)return NULL;
    CGRect box=CGRectMake(0,0,px,px);
    CGContextClipToMask(ctx,box,mask);
    CGContextSetFillColorWithColor(ctx,inkCG(tint,dark));
    CGContextFillRect(ctx,box);
    CGImageRef img=CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    if(img){
        if(!bucket){bucket=[NSMutableDictionary dictionaryWithCapacity:16];tintedIconCache[bucketKey]=bucket;}
        bucket[name]=(__bridge id)img;
        CGImageRelease(img);
        return (__bridge CGImageRef)bucket[name];
    }
    return NULL;
}
static void drawIconCG(CGContextRef ctx,NSString *name,NSRect b,int tint,BOOL dark,BOOL flipped) {
    CGAffineTransform ctm=CGContextGetCTM(ctx);
    CGFloat scale=MAX(1.0,hypot(ctm.a,ctm.b));
    if(fabs(scale-tintedIconScale)>0.01){[tintedIconCache removeAllObjects];tintedIconScale=scale;}
    CGImageRef img=NULL;
    if([name isEqual:@"cloudflare"] || ([name isEqual:@"cloudflareworkers"] && tint!=1)){
        size_t pw=MIN((size_t)ceil(NSWidth(b)*scale),(size_t)128);
        size_t ph=MIN((size_t)ceil(NSHeight(b)*scale),(size_t)128);
        img=fullColorIconCG(name,pw,ph);
    }else{
        size_t px=MIN((size_t)ceil(MAX(NSWidth(b),NSHeight(b))*scale),(size_t)128);
        img=tintedIconCG(name,px,tint,dark);
    }
    if(!img)return;
    if(flipped){
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx,NSMinX(b),NSMaxY(b));
        CGContextScaleCTM(ctx,1,-1);
        CGContextDrawImage(ctx,CGRectMake(0,0,NSWidth(b),NSHeight(b)),img);
        CGContextRestoreGState(ctx);
    }else{
        CGContextDrawImage(ctx,b,img);
    }
}
static void drawIcon(NSString *name,NSRect b,int tint) {
    NSGraphicsContext *gc=NSGraphicsContext.currentContext;
    drawIconCG(gc.CGContext,name,b,tint,darkAppearance(NSAppearance.currentDrawingAppearance),gc.isFlipped);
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
static void paintSky(CGContextRef ctx,NSRect b,BOOL dark) {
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
            if (!dark && x==282)CGContextSetRGBFillColor(ctx,1,1,.91,.32*fade);
            CGContextFillEllipseInRect(ctx,CGRectMake(x-.76,y-.76,1.52,1.52));
        }
    }
    CGContextRestoreGState(ctx);
}
// Only the header artwork is static. Keep one raster, at the exact size and
// backing scale of the current panel, and release it when the panel closes.
static CGImageRef skyImage, badgeImage;
static uint8_t *chartStrokeBuf;
static size_t chartStrokeCap;
static void clearSky(void) {
    if(skyImage){CGImageRelease(skyImage);skyImage=NULL;}
    if(badgeImage){CGImageRelease(badgeImage);badgeImage=NULL;}
    [tintedIconCache removeAllObjects];tintedIconScale=0;
    [ctLineCache removeAllObjects];ctLineCount=0;
    free(chartStrokeBuf);chartStrokeBuf=NULL;chartStrokeCap=0;
}
static void sky(NSRect b,BOOL dark) {
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGAffineTransform t=CGContextGetCTM(ctx);
    if(t.b || t.c || t.a<=0 || t.d>=0 || !NSEqualPoints(b.origin,NSZeroPoint)){
        paintSky(ctx,b,dark);return;
    }
    NSSize scale=NSMakeSize(t.a,-t.d);
    static NSSize lastSize,lastScale;
    static BOOL lastDark;
    if(!skyImage || !NSEqualSizes(lastSize,b.size) || !NSEqualSizes(lastScale,scale) || lastDark!=dark){
        if(skyImage){CGImageRelease(skyImage);skyImage=NULL;}
        size_t w=ceil(b.size.width*scale.width),h=ceil(b.size.height*scale.height);
        CGContextRef bitmap=CGBitmapContextCreate(NULL,w,h,8,0,srgbSpace(),
            kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
        if(!bitmap){paintSky(ctx,b,dark);return;}
        CGContextTranslateCTM(bitmap,0,h);
        // Fill the rounded-up bitmap. Copying a fractional last row would
        // replace the opaque canvas underneath with transparent pixels.
        CGContextScaleCTM(bitmap,w/b.size.width,-(CGFloat)h/b.size.height);
        paintSky(bitmap,b,dark);
        skyImage=CGBitmapContextCreateImage(bitmap);
        CGContextRelease(bitmap);
        if(!skyImage){paintSky(ctx,b,dark);return;}
        lastSize=b.size;lastScale=scale;lastDark=dark;
    }
    CGContextSaveGState(ctx);
    CGContextSetBlendMode(ctx,kCGBlendModeCopy);
    CGContextScaleCTM(ctx,1/scale.width,-1/scale.height);
    CGFloat height=CGImageGetHeight(skyImage);
    CGContextDrawImage(ctx,CGRectMake(0,-height,CGImageGetWidth(skyImage),height),skyImage);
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
        CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
        CGAffineTransform t=CGContextGetCTM(ctx);
        if(t.b==0 && t.c==0 && t.a>0 && t.d<0 && badge){
            size_t pw=(size_t)ceil(NSWidth(b)*t.a), ph=(size_t)ceil(NSHeight(b)*(-t.d));
            static size_t badgeW,badgeH;
            if(!badgeImage || badgeW!=pw || badgeH!=ph){
                if(badgeImage){CGImageRelease(badgeImage);badgeImage=NULL;}
                CGContextRef bm=CGBitmapContextCreate(NULL,pw,ph,8,pw*4,srgbSpace(),kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);
                if(bm){
                    CGPathRef clip=CGPathCreateWithRoundedRect(CGRectMake(0,0,pw,ph),pw*.28,ph*.28,NULL);
                    CGContextAddPath(bm,clip);CGContextClip(bm);CGPathRelease(clip);
                    [NSGraphicsContext saveGraphicsState];
                    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:bm flipped:NO];
                    [badge drawInRect:NSMakeRect(0,0,pw,ph) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
                    [NSGraphicsContext restoreGraphicsState];
                    badgeImage=CGBitmapContextCreateImage(bm);
                    CGContextRelease(bm);
                    badgeW=pw;badgeH=ph;
                }
            }
            if(badgeImage){
                CGContextSaveGState(ctx);
                CGContextTranslateCTM(ctx,NSMinX(b),NSMaxY(b));
                CGContextScaleCTM(ctx,1,-1);
                CGContextDrawImage(ctx,CGRectMake(0,0,NSWidth(b),NSHeight(b)),badgeImage);
                CGContextRestoreGState(ctx);
                return;
            }
        }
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
static void gauge(NSRect b,double used,double limit,BOOL paid,BOOL dark) {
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
        CGContextSetFillColorWithColor(ctx,inkCG(over?21:20,dark));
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
static void spark(CGContextRef ctx,NSRect b,NSData *values,int tint,BOOL dark) {
    const double *p=values.bytes;NSUInteger n=values.length/sizeof(double);if(n<2)return;
    double max=1;for(NSUInteger i=0;i<n;i++) max=MAX(max,p[i]);
    CGContextSaveGState(ctx);
    CGContextSetStrokeColorWithColor(ctx,inkCG(tint,dark));
    CGContextSetLineWidth(ctx,1.35);CGContextSetLineJoin(ctx,kCGLineJoinRound);
    CGFloat dx=NSWidth(b)/(n-1), h=NSHeight(b)-2, bot=NSMaxY(b)-1;
    CGContextMoveToPoint(ctx,b.origin.x,bot-p[0]*h/max);
    for(NSUInteger i=1;i<n;i++)CGContextAddLineToPoint(ctx,b.origin.x+i*dx,bot-p[i]*h/max);
    CGContextStrokePath(ctx);
    CGContextRestoreGState(ctx);
}

// One backing surface for static ink. Only controls and chart hover need NSViews.
typedef void (^Paint)(BOOL dark);
typedef NS_ENUM(uint8_t, DrawCmdKind) {
    CmdLabel, CmdShape, CmdArt, CmdIcon, CmdGauge, CmdSpark, CmdPlot, CmdBlock
};
typedef struct {
    DrawCmdKind kind;
    int8_t style, tint, align;
    uint8_t flags;
    int16_t size;
    int32_t x, y, w, h;
    double d1, d2;
    CFTypeRef obj;
} DrawCmd;
@interface CloudPlot : NSView
@property(nonatomic,copy) NSData *values;
@property(nonatomic) double peak;
@property(nonatomic) int64_t start, step;
@property(nonatomic) NSInteger hover, metric;
@property(nonatomic,weak) NSView *seriesView;
@property(nonatomic,strong) NSTrackingArea *tracking;
- (void)paintSeries;
@end
@interface CloudCanvas : NSView {
    DrawCmd *_cmds;
    NSUInteger _cmdCount, _cmdCap;
    NSMutableArray<NSAccessibilityElement *> *_readouts;
}
@property(nonatomic) BOOL hasToolTips;
- (void)clearCommands;
- (void)addCmd:(DrawCmd)cmd;
- (void)addStroke:(Paint)block;
@end
@implementation CloudCanvas
- (BOOL)isFlipped {return YES;}
- (BOOL)isOpaque {return YES;}
- (void)viewDidChangeEffectiveAppearance {[super viewDidChangeEffectiveAppearance];self.needsDisplay=YES;}
- (void)clearCommands {
    for(NSUInteger i=0;i<_cmdCount;i++)if(_cmds[i].obj)CFRelease(_cmds[i].obj);
    _cmdCount=0;_readouts=nil;
    if(_hasToolTips){[self removeAllToolTips];_hasToolTips=NO;}
}
- (void)dealloc {
    for(NSUInteger i=0;i<_cmdCount;i++)if(_cmds[i].obj)CFRelease(_cmds[i].obj);
    free(_cmds);
}
- (void)addCmd:(DrawCmd)cmd {
    if(_cmdCount==_cmdCap){
        _cmdCap=_cmdCap?_cmdCap*2:96;
        _cmds=realloc(_cmds,_cmdCap*sizeof(DrawCmd));
    }
    _cmds[_cmdCount++]=cmd;
}
- (void)addStroke:(Paint)block {
    DrawCmd cmd={.kind=CmdBlock,.obj=CFBridgingRetain([block copy])};
    [self addCmd:cmd];
}
- (NSArray *)accessibilityChildren {
    if(!_readouts){
        _readouts=[NSMutableArray arrayWithCapacity:_cmdCount/2];
        for(NSUInteger i=0;i<_cmdCount;i++){
            if(_cmds[i].kind!=CmdLabel)continue;
            const DrawCmd *c=&_cmds[i];
            NSAccessibilityElement *el=[NSAccessibilityElement accessibilityElementWithRole:NSAccessibilityStaticTextRole
                frame:NSZeroRect label:(__bridge NSString *)c->obj parent:self];
            [el setAccessibilityFrameInParentSpace:NSMakeRect(c->x,c->y,c->w,c->h)];
            [_readouts addObject:el];
        }
    }
    return [_readouts arrayByAddingObjectsFromArray:[super accessibilityChildren]?:@[]];
}
- (void)paintCanvas:(NSRect)dirty {
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    BOOL dark=darkAppearance(self.effectiveAppearance);
    CGContextSetBlendMode(ctx,kCGBlendModeCopy);
    CGContextSetFillColorWithColor(ctx,inkCG(6,dark));
    CGRect bg=dirty;
    if(_cmdCount>0 && _cmds[0].kind==CmdArt && _cmds[0].style==3 && _cmds[0].x==0 && _cmds[0].y==0 &&
       _cmds[0].w>=NSWidth(dirty) && bg.origin.y==0 && bg.size.height>_cmds[0].h){
        bg.origin.y=_cmds[0].h;bg.size.height-=_cmds[0].h;
    }
    CGContextFillRect(ctx,bg);
    CGContextSetBlendMode(ctx,kCGBlendModeNormal);
    CGContextSetTextMatrix(ctx,CGAffineTransformMakeScale(1,-1));
    for(NSUInteger i=0;i<_cmdCount;i++){
        const DrawCmd *c=&_cmds[i];
        switch(c->kind){
            case CmdLabel:
                drawLabelCT(ctx,(__bridge NSString *)c->obj,CGRectMake(c->x,c->y,c->w,c->h),c->size,c->style,c->tint,c->align,dark,c->flags!=0);
                break;
            case CmdShape:
                fillCG(ctx,CGRectMake(c->x,c->y,c->w,c->h),c->size,inkCG(c->tint,dark));
                break;
            case CmdArt:
                artwork(NSMakeRect(c->x,c->y,c->w,c->h),c->style,dark);
                break;
            case CmdIcon:
                drawIconCG(ctx,(__bridge NSString *)c->obj,NSMakeRect(c->x+(28-c->size)*.5,c->y+(28-c->size)*.5,c->size,c->size),c->tint,dark,YES);
                break;
            case CmdGauge:
                gauge(NSMakeRect(22,c->y,356,c->h),c->d1,c->d2,c->style,dark);
                break;
            case CmdSpark:
                spark(ctx,NSMakeRect(222,c->y,52,22),(__bridge NSData *)c->obj,c->tint,dark);
                break;
            case CmdPlot: {
                CloudPlot *v=(__bridge CloudPlot *)c->obj;
                if(!v.seriesView)[v paintSeries];
                break;
            }
            case CmdBlock:
                ((__bridge Paint)c->obj)(dark);
                break;
        }
    }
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
// Direct BGRA8888 rasterizer for the smooth cubic chart (exact E(u) LUT for
// the vertical gradient area + 2D capsule SDF for uniform round-join strokes).
static float chartCurveLUT[257];
static void initChartCurveLUT(void) {
    static BOOL ready;
    if(ready)return;
    ready=YES;
    for(int i=0;i<=256;i++){
        double u=i/256.0, lo=0, hi=1;
        for(int k=0;k<22;k++){
            double t=0.5*(lo+hi);
            double x=t*(1.08+t*(-0.24+0.16*t));
            if(x<u)lo=t;else hi=t;
        }
        double t=0.5*(lo+hi);
        chartCurveLUT[i]=(float)(t*t*(3.0-2.0*t));
    }
}
static inline float chartCurveE(float u) {
    float f=u*256.0f;
    int idx=(int)f;
    if(idx<=0)return 0.0f;
    if(idx>=256)return 1.0f;
    return chartCurveLUT[idx]+(chartCurveLUT[idx+1]-chartCurveLUT[idx])*(f-idx);
}
static inline uint32_t div255(uint32_t x) { return ((x+128u)*257u)>>16; }
static inline uint32_t blendPremul32(uint32_t dst,uint32_t s0,uint32_t s1,uint32_t s2,uint32_t sa) {
    uint32_t inv=255u-sa;
    uint32_t o0=s0+div255((dst&0xFFu)*inv);
    uint32_t o1=s1+div255(((dst>>8)&0xFFu)*inv);
    uint32_t o2=s2+div255(((dst>>16)&0xFFu)*inv);
    uint32_t oa=sa+div255(((dst>>24)&0xFFu)*inv);
    return o0|(o1<<8)|(o2<<16)|(oa<<24);
}
static void stampChartCapsule(uint8_t *buf,int W,int H,float x0,float y0,float x1,float y1,float r,int *minRow,int *maxRow) {
    float vx=x1-x0, vy=y1-y0;
    float len2=vx*vx+vy*vy;
    float invLen2=len2>1e-6f?1.0f/len2:0.0f;
    float outer=r+0.5f, inner=MAX(0.0f,r-0.5f);
    float outer2=outer*outer, inner2=inner*inner;
    int c0=MAX(0,(int)floorf(MIN(x0,x1)-outer));
    int c1=MIN(W-1,(int)ceilf(MAX(x0,x1)+outer));
    int r0=MAX(0,(int)floorf(MIN(y0,y1)-outer));
    int r1=MIN(H-1,(int)ceilf(MAX(y0,y1)+outer));
    if(r0<*minRow)*minRow=r0;
    if(r1>*maxRow)*maxRow=r1;
    for(int ry=r0;ry<=r1;ry++){
        float py=ry+0.5f-y0;
        uint8_t *row=buf+ry*W;
        for(int cx=c0;cx<=c1;cx++){
            if(row[cx]==255)continue;
            float px=cx+0.5f-x0;
            float t=(px*vx+py*vy)*invLen2;
            if(t<0.0f)t=0.0f;else if(t>1.0f)t=1.0f;
            float dx=px-t*vx, dy=py-t*vy;
            float d2=dx*dx+dy*dy;
            if(d2>=outer2)continue;
            uint8_t a=d2<=inner2?255:(uint8_t)lroundf((outer-sqrtf(d2))*255.0f);
            if(a>row[cx])row[cx]=a;
        }
    }
}
static BOOL paintSeriesBitmap(CGContextRef ctx,const double *data,NSInteger n,double peak,
                              CGFloat bw,CGFloat bh,BOOL dark) {
    uint8_t *base=CGBitmapContextGetData(ctx);
    if(!base || CGBitmapContextGetBitsPerPixel(ctx)!=32)return NO;
    CGBitmapInfo bi=CGBitmapContextGetBitmapInfo(ctx);
    CGImageAlphaInfo alpha=bi&kCGBitmapAlphaInfoMask;
    CGBitmapInfo order=bi&kCGBitmapByteOrderMask;
    BOOL isBGRA=(alpha==kCGImageAlphaPremultipliedFirst || alpha==kCGImageAlphaNoneSkipFirst) &&
                order==kCGBitmapByteOrder32Little;
    BOOL isRGBA=(alpha==kCGImageAlphaPremultipliedLast || alpha==kCGImageAlphaNoneSkipLast) &&
                (order==kCGBitmapByteOrderDefault || order==kCGBitmapByteOrder32Big);
    if(!isBGRA && !isRGBA)return NO;
    CGAffineTransform ctm=CGContextGetCTM(ctx);
    if(ctm.b!=0 || ctm.c!=0 || ctm.a<=0 || ctm.d>=0)return NO;
    size_t bpr=CGBitmapContextGetBytesPerRow(ctx);
    size_t ctxW=CGBitmapContextGetWidth(ctx), ctxH=CGBitmapContextGetHeight(ctx);
    CGFloat sx=ctm.a, sy=-ctm.d;
    CGFloat px0=ctm.tx, py0=(CGFloat)ctxH-ctm.ty;
    int boxX0=MAX(0,(int)floor(px0)), boxX1=MIN((int)ctxW-1,(int)ceil(px0+bw*sx));
    int boxY0=MAX(0,(int)floor(py0)), boxY1=MIN((int)ctxH-1,(int)ceil(py0+bh*sy));
    int boxW=boxX1-boxX0+1, boxH=boxY1-boxY0+1;
    if(boxW<=0 || boxH<=0 || boxW>4096)return NO;

    initChartCurveLUT();
    CGFloat w=bw-8, h=bh-5, dx=w/(n-1);
    unsigned gridRGB=dark?kNightColors[8]:kDayColors[8];
    unsigned accentRGB=dark?kNightColors[10]:kDayColors[10];

    // Map RGB to byte order (byte0, byte1, byte2, alpha=byte3) once.
    uint32_t g0=isRGBA?((gridRGB>>16)&255u):(gridRGB&255u);
    uint32_t g1=(gridRGB>>8)&255u;
    uint32_t g2=isRGBA?(gridRGB&255u):((gridRGB>>16)&255u);
    uint32_t a0=isRGBA?((accentRGB>>16)&255u):(accentRGB&255u);
    uint32_t a1=(accentRGB>>8)&255u;
    uint32_t a2=isRGBA?(accentRGB&255u):((accentRGB>>16)&255u);

    // 1. Dashed horizontal grid lines (3pt dash, 3pt gap, 0.8pt stroke)
    uint32_t gridOpaque=g0|(g1<<8)|(g2<<16)|(255u<<24);
    for(int i=0;i<4;i++){
        CGFloat ypt=6.0+(h-6.0)*i/3.0;
        CGFloat ytop=py0+(ypt-0.4)*sy, ybot=py0+(ypt+0.4)*sy;
        int r0=MAX(boxY0,(int)floor(ytop)), r1=MIN(boxY1,(int)floor(ybot));
        for(int r=r0;r<=r1;r++){
            CGFloat covY=MIN((CGFloat)(r+1),ybot)-MAX((CGFloat)r,ytop);
            if(covY<=0)continue;
            uint32_t *row=(uint32_t *)(base+r*bpr);
            for(CGFloat xpt=4.0;xpt<w+4.0;xpt+=6.0){
                CGFloat xl=px0+xpt*sx, xr=px0+MIN(xpt+3.0,w+4.0)*sx;
                int c0=MAX(boxX0,(int)floor(xl)), c1=MIN(boxX1,(int)floor(xr));
                for(int c=c0;c<=c1;c++){
                    CGFloat covX=MIN((CGFloat)(c+1),xr)-MAX((CGFloat)c,xl);
                    uint32_t sa=(uint32_t)lround(covX*covY*255.0);
                    if(!sa)continue;
                    row[c]=sa>=255?gridOpaque:blendPremul32(row[c],div255(g0*sa),div255(g1*sa),div255(g2*sa),sa);
                }
            }
        }
    }

    CGFloat minYpt=h;
    for(NSInteger i=0;i<n;i++){
        if(data[i]<0)continue;
        CGFloat ypt=h-(h-5.0)*data[i]/peak;
        if(ypt<minYpt)minYpt=ypt;
    }
    CGFloat yBasePx=py0+h*sy, yMinPx=py0+minYpt*sy, gradSpan=MAX(1.0,yBasePx-yMinPx);

    // 2. Exact cubic y(x) per pixel column for smooth vertical area gradient
    int colStart=MAX(boxX0,(int)floor(px0+4.0*sx));
    int colEnd=MIN(boxX1,(int)ceil(px0+(w+4.0)*sx));
    int numCols=colEnd-colStart+1;
    if(numCols<=0 || numCols>4096)return YES;
    float curveY[4096];
    CGFloat invSx=1.0/sx, invDx=1.0/dx;
    float minCurvePx=(float)yBasePx;
    BOOL hasArea=NO;
    for(int ci=0;ci<numCols;ci++){
        CGFloat xpt=(colStart+ci+0.5-px0)*invSx-4.0;
        if(xpt<0 || xpt>w){curveY[ci]=-1.0f;continue;}
        CGFloat pos=xpt*invDx;
        NSInteger i=(NSInteger)floor(pos);
        if(i>=n-1)i=n-2;
        if(i<0)i=0;
        if(data[i]<0 || data[i+1]<0){curveY[ci]=-1.0f;continue;}
        CGFloat y0pt=h-(h-5.0)*data[i]/peak, y1pt=h-(h-5.0)*data[i+1]/peak;
        float ypx=(float)(py0+(y0pt+(y1pt-y0pt)*chartCurveE((float)(pos-i)))*sy);
        curveY[ci]=ypx;
        hasArea=YES;
        if(ypx<minCurvePx)minCurvePx=ypx;
    }

    // 3. Stamp 2D capsules along exact cubic sub-segments into compact alpha mask
    size_t need=(size_t)boxW*(size_t)boxH;
    if(need>chartStrokeCap){
        free(chartStrokeBuf);
        chartStrokeBuf=malloc(need);
        chartStrokeCap=chartStrokeBuf?need:0;
    }
    if(!chartStrokeBuf)return NO;
    memset(chartStrokeBuf,0,need);
    float halfW=(float)(0.9*sy);
    int strokeMinRow=boxH, strokeMaxRow=-1;
    static const float kSub4X[4]={0.2575f,0.5f,0.7425f,1.0f};
    static const float kSub4Y[4]={0.15625f,0.5f,0.84375f,1.0f};
    int sub=MAX(4,MIN(8,(int)ceil(dx*sx/3.0)));
    for(NSInteger i=0;i<n;i++){
        if(data[i]<0)continue;
        float x0=(float)(px0+(4.0+i*dx)*sx)-boxX0;
        float y0=(float)(py0+(h-(h-5.0)*data[i]/peak)*sy)-boxY0;
        BOOL first=(i==0 || data[i-1]<0), last=(i==n-1 || data[i+1]<0);
        if(first && last){
            stampChartCapsule(chartStrokeBuf,boxW,boxH,x0,y0,x0,y0,(float)(1.6*sy),&strokeMinRow,&strokeMaxRow);
        }else if(!last){
            float x1=(float)(px0+(4.0+(i+1)*dx)*sx)-boxX0;
            float y1=(float)(py0+(h-(h-5.0)*data[i+1]/peak)*sy)-boxY0;
            float dxs=x1-x0, dys=y1-y0;
            if(fabsf(dys)<1.5f){
                stampChartCapsule(chartStrokeBuf,boxW,boxH,x0,y0,x1,y1,halfW,&strokeMinRow,&strokeMaxRow);
            }else if(sub==4){
                float px=x0, py=y0;
                for(int k=0;k<4;k++){
                    float nx=x0+dxs*kSub4X[k], ny=y0+dys*kSub4Y[k];
                    stampChartCapsule(chartStrokeBuf,boxW,boxH,px,py,nx,ny,halfW,&strokeMinRow,&strokeMaxRow);
                    px=nx;py=ny;
                }
            }else{
                float px=x0, py=y0;
                for(int k=1;k<=sub;k++){
                    float t=(float)k/sub, u=1.0f-t;
                    float nx=x0+dxs*(t*(1.08f*u*u+t*(1.92f*u+t)));
                    float ny=y0+dys*(t*t*(3.0f-2.0f*t));
                    stampChartCapsule(chartStrokeBuf,boxW,boxH,px,py,nx,ny,halfW,&strokeMinRow,&strokeMaxRow);
                    px=nx;py=ny;
                }
            }
        }
    }

    // 4. Single row-major composite pass: vertical gradient area + antialiased stroke
    uint32_t accentOpaque=a0|(a1<<8)|(a2<<16)|(255u<<24);
    int rowAreaBot=MIN(boxY1,(int)floor(yBasePx));
    int rFirst=boxY1+1, rLast=boxY0-1;
    if(hasArea){rFirst=MIN(rFirst,MAX(boxY0,(int)floorf(minCurvePx)));rLast=MAX(rLast,rowAreaBot);}
    if(strokeMinRow<=strokeMaxRow){rFirst=MIN(rFirst,boxY0+strokeMinRow);rLast=MAX(rLast,boxY0+strokeMaxRow);}
    int colOff=colStart-boxX0;
    for(int r=rFirst;r<=rLast;r++){
        uint32_t *dstRow=(uint32_t *)(base+r*bpr)+boxX0;
        const uint8_t *sRow=(r>=boxY0+strokeMinRow && r<=boxY0+strokeMaxRow)?(chartStrokeBuf+(r-boxY0)*boxW):NULL;
        if(hasArea && r<=rowAreaBot){
            double f=((r+0.5)-yMinPx)/gradSpan;
            if(f<0)f=0;else if(f>1)f=1;
            double ga=0.24*(1.0-f)+0.02*f;
            float botCov=(r<rowAreaBot)?1.0f:(float)(yBasePx-r);
            if(botCov>1.0f)botCov=1.0f;
            uint32_t gsa=(uint32_t)lround(ga*botCov*255.0);
            uint32_t gs0=div255(a0*gsa), gs1=div255(a1*gsa), gs2=div255(a2*gsa);
            for(int ci=0;ci<numCols;ci++){
                float yc=curveY[ci];
                if(yc<0 || r+1.0f<=yc)continue;
                int bx=colOff+ci;
                if(sRow && sRow[bx]==255)continue;
                if(r>=yc)dstRow[bx]=blendPremul32(dstRow[bx],gs0,gs1,gs2,gsa);
                else{
                    uint32_t sa=(uint32_t)lround(ga*(r+1.0f-yc)*botCov*255.0);
                    if(sa)dstRow[bx]=blendPremul32(dstRow[bx],div255(a0*sa),div255(a1*sa),div255(a2*sa),sa);
                }
            }
        }
        if(sRow){
            for(int bx=0;bx<boxW;bx++){
                uint32_t sa=sRow[bx];
                if(!sa)continue;
                dstRow[bx]=sa==255?accentOpaque:blendPremul32(dstRow[bx],div255(a0*sa),div255(a1*sa),div255(a2*sa),sa);
            }
        }
    }
    return YES;
}
- (void)paintSeries {
    NSInteger n=_values.length/sizeof(double);
    if (n<2) return;
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    if(!_seriesView)CGContextTranslateCTM(ctx,NSMinX(self.frame),NSMinY(self.frame));
    BOOL dark=darkAppearance(NSAppearance.currentDrawingAppearance);
    if(paintSeriesBitmap(ctx,_values.bytes,n,_peak,NSWidth(self.bounds),NSHeight(self.bounds),dark)){
        CGContextRestoreGState(ctx);
        return;
    }
    CGFloat h=NSHeight(self.bounds)-5,w=NSWidth(self.bounds)-8;
    CGContextClipToRect(ctx,self.bounds);
    CGFloat dash[]={3,3};
    CGContextSetLineDash(ctx,0,dash,2);CGContextSetLineWidth(ctx,.8);
    CGContextSetStrokeColorWithColor(ctx,inkCG(8,dark));
    for (int i=0;i<4;i++){CGFloat y=6+(h-6)*i/3;CGContextMoveToPoint(ctx,4,y);CGContextAddLineToPoint(ctx,w+4,y);}
    CGContextStrokePath(ctx);CGContextSetLineDash(ctx,0,NULL,0);
    CGMutablePathRef path=CGPathCreateMutable(),area=CGPathCreateMutable(),dots=CGPathCreateMutable();
    CGFloat minY=[self buildSeries:path area:area dots:dots];
    CGColorRef accent=inkCG(10,dark);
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
        else if(_metric==10)value=[NSString stringWithFormat:@"%.2f views/visit",data[active]];
        else if(_metric==1 || _metric==11)value=data[active]>0 && data[active]<.01?@"<0.01%":[NSString stringWithFormat:@"%.2f%%",data[active]];
        else if(_metric>=6)value=[NSString stringWithFormat:@"%.0f %@",data[active],@[@"views",@"visits",@"req",@"errors"][_metric-6]];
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
// These controls are positioned and drawn edge-to-edge in explicit frames.
// Avoid AppKit measuring the standard button bezel on every content change.
- (NSEdgeInsets)alignmentRectInsets { return NSEdgeInsetsZero; }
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

// AppKit supplies a linear clock and draws the selection. Blood owns the
// duration, easing and interpolation used by every segmented control.
extern double cloudy_slide_duration(double origin,double target);
extern double cloudy_slide_position(double origin,double target,double progress);

@interface CloudSegments : NSSegmentedControl
@property NSInteger initialIndex;
@property(nonatomic,copy) NSString *spec;
@property(nonatomic) CGFloat lastW;
@property(nonatomic) CGFloat origin,progress;
@property(nonatomic,readonly) CGFloat position;
@property(nonatomic) BOOL sliding;
@property(nonatomic) NSUInteger slideID;
- (void)slideFrom:(CGFloat)index;
@end
@implementation CloudSegments
+ (id)defaultAnimationForKey:(NSString *)key {
    if([key isEqual:@"progress"])return [CABasicAnimation animation];
    return [super defaultAnimationForKey:key];
}
- (void)setProgress:(CGFloat)value { _progress=value; self.needsDisplay=YES; }
- (CGFloat)position {
    return _sliding?cloudy_slide_position(_origin,self.initialIndex,_progress):self.initialIndex;
}
- (void)slideFrom:(CGFloat)index {
    NSUInteger token=++_slideID;
    _sliding=YES;_origin=index;self.progress=0;
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
        ctx.duration=cloudy_slide_duration(index,self.initialIndex);
        ctx.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
        self.animator.progress=1;
    } completionHandler:^{
        if(self.slideID==token){self.sliding=NO;self.needsDisplay=YES;}
    }];
}
- (void)drawLabels:(BOOL)selected inside:(NSRect)clip width:(CGFloat)w {
    NSArray *icons=nil;
    if(self.segmentCount==3 && w>=88 && [[self labelForSegment:0] isEqual:@"Workers"])icons=@[@"cloudflareworkers",@"window",@"layers"];
    if(self.segmentCount==2 && [[self labelForSegment:0] isEqual:@"General"])icons=@[@"sliders",@"cloudflare"];
    CGFloat h=NSHeight(self.bounds);
    NSDictionary *a=@{NSFontAttributeName:typeface(w<56?10:w<75?11:12,5),
                      NSForegroundColorAttributeName:ink(selected?0:1)};
    for(NSInteger i=0;i<self.segmentCount;i++){
        CGFloat x=2+i*w;
        if(x>=NSMaxX(clip) || x+w<=NSMinX(clip))continue;
        NSString *label=[self labelForSegment:i];
        NSSize size=[label sizeWithAttributes:a];
        BOOL wide=icons && [icons[i] isEqual:@"cloudflare"];
        CGFloat iw=wide?22:15, ih=wide?10:15, gap=icons?(iw+6):0;
        CGFloat left=round(x+(w-size.width-gap)/2);
        if(icons){
            drawIcon(icons[i],NSMakeRect(left,round((h-ih)/2),iw,ih),selected?10:1);
            left+=gap;
        }
        [label drawAtPoint:NSMakePoint(left,round((h-size.height)/2)) withAttributes:a];
    }
}
- (void)drawRect:(NSRect)dirty {
    if(!self.segmentCount)return;
    NSRect b=self.bounds;
    CGFloat w=(NSWidth(b)-4)/self.segmentCount;
    CGFloat index=self.position;
    NSRect thumb=NSMakeRect(2+index*w,2,w,NSHeight(b)-4);
    fill(b,9,ink(7));
    [self drawLabels:NO inside:b width:w];
    // The selection reveals the active icons and text as it passes over them.
    // Keep both copies at identical coordinates so the labels never shift.
    [NSGraphicsContext saveGraphicsState];
    NSBezierPath *shape=[NSBezierPath bezierPathWithRoundedRect:thumb xRadius:7 yRadius:7];
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSetShadowWithColor(ctx,CGSizeMake(0,-.5),2,[NSColor colorWithWhite:0 alpha:.15].CGColor);
    [(darkAppearance(self.effectiveAppearance)?rgb(0x494546):ink(6)) setFill];
    [shape fill];
    CGContextSetShadowWithColor(ctx,CGSizeZero,0,NULL);
    [shape addClip];
    [self drawLabels:YES inside:thumb width:w];
    [NSGraphicsContext restoreGraphicsState];
}
@end
