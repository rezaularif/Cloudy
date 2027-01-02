// Keep the native search field, footer and Add account action outside the
// scroller. One container handles input/accessibility with zero backing store,
// while a viewport-sized IOSurface child draws only the visible rows.
@interface AccountItem : NSAccessibilityElement
@property(nonatomic) int actionCode;
@end
@implementation AccountItem
- (BOOL)accessibilityPerformPress { enqueue(_actionCode); return YES; }
@end

@class AccountList;
@interface AccountSurface : CloudCanvas
@property(nonatomic,weak) AccountList *list;
@end

@interface AccountList : NSView <NSViewToolTipOwner>
@property(nonatomic,copy) NSArray<NSDictionary *> *rows;
@property(nonatomic,copy) NSArray<NSNumber *> *tops;
@property(nonatomic,copy) NSArray<NSDictionary *> *headings;
@property(nonatomic) CGFloat rowHeight;
@property(nonatomic) NSInteger hovered, pressed, focused;
@property(nonatomic,strong) NSTrackingArea *tracking;
@property(nonatomic,strong) NSArray<NSAccessibilityElement *> *a11y;
@property(nonatomic,strong) AccountSurface *surface;
- (void)paintRows:(NSRect)area;
@end

@implementation AccountSurface
- (BOOL)isOpaque {return NO;}
- (NSView *)hitTest:(NSPoint)point {(void)point;return nil;}
- (void)paintCanvas:(NSRect)dirty {
    (void)dirty;
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,0,-NSMinY(self.frame));
    [_list paintRows:self.frame];
    CGContextRestoreGState(ctx);
}
@end

@implementation AccountList
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstResponder {return _rows.count>0;}
- (BOOL)becomeFirstResponder {
    if(!_rows.count)return NO;
    _focused=0;
    for(NSInteger i=0;i<(NSInteger)_rows.count;i++)if([_rows[i][@"selected"] boolValue]){_focused=i;break;}
    [self scrollRectToVisible:[self rectForRow:_focused]];
    _surface.needsDisplay=YES;
    return YES;
}
- (BOOL)resignFirstResponder { _focused=-1;_surface.needsDisplay=YES;return YES; }
- (NSRect)rectForRow:(NSInteger)i {
    return (i>=0 && i<(NSInteger)_rows.count) ? NSMakeRect(0,_tops[i].doubleValue,NSWidth(self.bounds),_rowHeight) : NSZeroRect;
}
- (NSInteger)rowAtPoint:(NSPoint)p {
    if(p.x<0 || p.x>=NSWidth(self.bounds))return -1;
    for(NSInteger i=0;i<(NSInteger)_rows.count;i++){
        CGFloat y=_tops[i].doubleValue;
        if(p.y>=y && p.y<y+_rowHeight)return i;
        if(y>p.y)break;
    }
    return -1;
}
- (void)keyDown:(NSEvent *)event {
    if(!_rows.count){[super keyDown:event];return;}
    NSInteger max=(NSInteger)_rows.count-1;
    switch(event.keyCode){
        case 126: _focused=MAX(0,(_focused<0?0:_focused-1)); break;
        case 125: _focused=MIN(max,_focused+1); break;
        case 115: _focused=0; break;
        case 119: _focused=max; break;
        case 36: case 49: case 76:
            if(_focused>=0 && _focused<=max)enqueue(200+[_rows[_focused][@"index"] intValue]);
            return;
        default: [super keyDown:event]; return;
    }
    [self scrollRectToVisible:[self rectForRow:_focused]];
    _surface.needsDisplay=YES;
}
- (void)syncSurface {
    NSRect vis=self.visibleRect;
    if(NSIsEmptyRect(vis))vis=NSMakeRect(0,0,NSWidth(self.bounds),MIN(NSHeight(self.bounds),480));
    if(!NSEqualRects(_surface.frame,vis))_surface.frame=vis;
    _surface.needsDisplay=YES;
}
- (void)boundsChanged:(NSNotification *)n {(void)n;[self syncSurface];}
- (void)dealloc {[NSNotificationCenter.defaultCenter removeObserver:self];}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_tracking)return;
    _tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)setHover:(NSInteger)i {
    if(_hovered==i)return;
    _hovered=i;
    _surface.needsDisplay=YES;
}
- (void)mouseMoved:(NSEvent *)e { [self setHover:[self rowAtPoint:[self convertPoint:e.locationInWindow fromView:nil]]]; }
- (void)mouseEntered:(NSEvent *)e { [self mouseMoved:e]; }
- (void)mouseExited:(NSEvent *)e { (void)e; [self setHover:-1]; }
- (void)mouseDown:(NSEvent *)event {
    NSInteger start=[self rowAtPoint:[self convertPoint:event.locationInWindow fromView:nil]];
    if(start<0)return;
    _pressed=start;
    _surface.needsDisplay=YES;
    BOOL inside=YES;
    while(event.type!=NSEventTypeLeftMouseUp){
        event=[self.window nextEventMatchingMask:NSEventMaskLeftMouseDragged|NSEventMaskLeftMouseUp];
        if(!event)break;
        BOOL now=[self rowAtPoint:[self convertPoint:event.locationInWindow fromView:nil]]==start;
        if(now!=inside){ inside=now; _pressed=inside?start:-1; _surface.needsDisplay=YES; }
    }
    _pressed=-1;
    _surface.needsDisplay=YES;
    if(inside)enqueue(200+[_rows[start][@"index"] intValue]);
}
- (NSString *)view:(NSView *)view stringForToolTip:(NSToolTipTag)tag point:(NSPoint)point userData:(void *)data {
    (void)view;(void)tag;(void)point;
    NSDictionary *row=_rows[(uintptr_t)data];
    return [NSString stringWithFormat:@"%@ · %@",row[@"name"],row[@"meta"]];
}
- (NSArray *)accessibilityChildren {
    if(!_a11y){
        NSMutableArray *items=[NSMutableArray arrayWithCapacity:_rows.count];
        for(NSInteger i=0;i<(NSInteger)_rows.count;i++){
            NSDictionary *row=_rows[i];
            AccountItem *el=[AccountItem accessibilityElementWithRole:NSAccessibilityButtonRole frame:NSZeroRect
                label:[NSString stringWithFormat:@"%@ · %@",row[@"name"],row[@"meta"]] parent:self];
            [el setAccessibilityFrameInParentSpace:[self rectForRow:i]];
            [el setAccessibilityValue:[row[@"selected"] boolValue]?@"Selected":@""];
            el.actionCode=200+[row[@"index"] intValue];
            [items addObject:el];
        }
        _a11y=items;
    }
    return _a11y;
}
- (void)paintRows:(NSRect)area {
    CGFloat w=NSWidth(self.bounds), h=_rowHeight;
    NSDictionary *headAttr=@{NSFontAttributeName:typeface(12,1),NSForegroundColorAttributeName:ink(1),NSParagraphStyleAttributeName:paraStyle(0)};
    for(NSDictionary *hd in _headings){
        NSRect r=NSMakeRect(7,[hd[@"y"] doubleValue]+8,w-14,17);
        if(NSIntersectsRect(r,area))[hd[@"text"] drawInRect:r withAttributes:headAttr];
    }
    const int tints[]={2,12,3,17,4}, washes[]={14,16,15,9,18};
    BOOL trailing=width>240 && page==7;
    CGFloat available=w-49-(trailing?104:30);
    for(NSInteger i=0;i<(NSInteger)_rows.count;i++){
        CGFloat top=_tops[i].doubleValue;
        NSRect b=NSMakeRect(0,top,w,h);
        if(!NSIntersectsRect(b,area))continue;
        NSDictionary *entry=_rows[i];
        BOOL selected=[entry[@"selected"] boolValue], issue=[entry[@"issue"] boolValue];
        NSString *name=entry[@"name"];
        CGFloat mid=top+h/2;
        if(selected || i==_hovered || i==_pressed || i==_focused)fill(NSInsetRect(b,0,2),8,ink(selected?14:7));
        else fill(NSMakeRect(49,top+h-1,w-56,1),0,ink(8));
        if(i==_focused){
            NSBezierPath *ring=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(b,1,3) xRadius:8 yRadius:8];
            ring.lineWidth=1.5;[ink(2) setStroke];[ring stroke];
        }
        NSUInteger idx=[entry[@"index"] unsignedIntegerValue]%5;
        fill(NSMakeRect(7,mid-15,30,30),9,ink(washes[idx]));
        NSString *letter=name.length?[[name substringWithRange:[name rangeOfComposedCharacterSequenceAtIndex:0]] uppercaseString]:@"";
        [letter drawInRect:NSMakeRect(7,mid-8,30,18) withAttributes:@{NSFontAttributeName:typeface(13,1),NSForegroundColorAttributeName:ink(tints[idx]),NSParagraphStyleAttributeName:paraStyle(1)}];
        [name drawInRect:NSMakeRect(49,mid-17,available,18) withAttributes:@{NSFontAttributeName:typeface(13,1),NSForegroundColorAttributeName:ink(0),NSParagraphStyleAttributeName:paraStyle(0)}];
        [entry[@"meta"] drawInRect:NSMakeRect(49,mid+2,available,16) withAttributes:@{NSFontAttributeName:typeface(11,0),NSForegroundColorAttributeName:ink(issue?4:1),NSParagraphStyleAttributeName:paraStyle(0)}];
        if(trailing)[entry[@"suffix"] drawInRect:NSMakeRect(w-104,mid-7,73,16) withAttributes:@{NSFontAttributeName:typeface(11,2),NSForegroundColorAttributeName:ink(1),NSParagraphStyleAttributeName:paraStyle(2)}];
        if(page==7 || selected || issue)drawIcon(selected?@"check":issue?@"warning":@"chevron-right",NSMakeRect(w-22,mid-7,14,14),selected?2:issue?4:13);
    }
}
@end

void cloudy_directory(const void *p,size_t n,int y,int height) { @autoreleasepool {
    NSArray *rows=array([NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:p length:n] options:0 error:nil]);
    CGFloat inset=width<400?7:15, h=width<400?49:55;
    // Extend the clip view into the trailing margin without moving the rows.
    // On short displays the outer panel may have its own thumb in that margin.
    CGFloat scale=NSWidth(root.frame)/width;
    CGFloat outer=NSHeight(root.frame)>panelSize.height?ceil(scrollHitWidth/scale):0;
    CGFloat w=width-2*inset-outer;
    CloudScrollView *scroll=[[CloudScrollView alloc] initWithFrame:NSMakeRect(inset,y,w+inset,height)];
    NSMutableArray<NSNumber *> *tops=[NSMutableArray arrayWithCapacity:rows.count];
    NSMutableArray<NSDictionary *> *headings=[NSMutableArray new];
    CGFloat top=0;
    for(NSDictionary *row in rows){
        if([row[@"section"] length]){ [headings addObject:@{@"text":row[@"section"],@"y":@(top)}]; top+=30; }
        [tops addObject:@(top)]; top+=h;
    }
    AccountList *list=[[AccountList alloc] initWithFrame:NSMakeRect(0,0,w,top)];
    list.rows=rows;list.tops=tops;list.headings=headings;list.rowHeight=h;list.hovered=-1;list.pressed=-1;list.focused=-1;
    AccountSurface *surface=[[AccountSurface alloc] initWithFrame:NSMakeRect(0,0,w,MIN(top,(CGFloat)height))];
    surface.list=list;list.surface=surface;
    [list addSubview:surface];
    for(NSUInteger i=0;i<rows.count;i++)[list addToolTipRect:NSMakeRect(0,tops[i].doubleValue,w,h) owner:list userData:(void *)(uintptr_t)i];
    scroll.documentView=list;
    scroll.contentView.postsBoundsChangedNotifications=YES;
    [NSNotificationCenter.defaultCenter addObserver:list selector:@selector(boundsChanged:) name:NSViewBoundsDidChangeNotification object:scroll.contentView];
    [root addSubview:scroll];
}}
