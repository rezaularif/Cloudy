// Keep the native search field, footer and Add account action outside the
// scroller. An account's action uses its original index even after filtering.
@interface AccountList : NSView
@end
@implementation AccountList
- (BOOL)isFlipped {return YES;}
@end

@interface AccountRow : CloudButton
@property(copy) NSDictionary *entry;
@end
@implementation AccountRow
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    BOOL selected=[self.entry[@"selected"] boolValue];
    CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds),mid=h/2;
    BOOL issue=[self.entry[@"issue"] boolValue];
    NSString *name=self.entry[@"name"];
    if(selected || self.hovered || self.highlighted)fill(NSInsetRect(self.bounds,0,2),8,ink(selected?14:7));
    else fill(NSMakeRect(49,h-1,w-56,1),0,ink(8));
    const int tints[]={2,12,3,17,4},washes[]={14,16,15,9,18};
    NSUInteger index=[self.entry[@"index"] unsignedIntegerValue]%5;
    fill(NSMakeRect(7,mid-15,30,30),9,ink(washes[index]));
    NSString *letter=name.length?[[name substringWithRange:[name rangeOfComposedCharacterSequenceAtIndex:0]] uppercaseString]:@"";
    NSMutableParagraphStyle *p=[NSMutableParagraphStyle new];p.lineBreakMode=NSLineBreakByTruncatingTail;
    p.alignment=NSTextAlignmentCenter;
    [letter drawInRect:NSMakeRect(7,mid-8,30,18) withAttributes:@{NSFontAttributeName:typeface(13,1),NSForegroundColorAttributeName:ink(tints[index]),NSParagraphStyleAttributeName:p}];
    p.alignment=NSTextAlignmentLeft;
    BOOL trailing=width>240 && page==7;
    CGFloat available=w-49-(trailing?104:30);
    [name drawInRect:NSMakeRect(49,mid-17,available,18) withAttributes:@{NSFontAttributeName:typeface(13,1),NSForegroundColorAttributeName:ink(0),NSParagraphStyleAttributeName:p}];
    [self.entry[@"meta"] drawInRect:NSMakeRect(49,mid+2,available,16) withAttributes:@{NSFontAttributeName:typeface(11,0),NSForegroundColorAttributeName:ink(issue?4:1),NSParagraphStyleAttributeName:p}];
    if(trailing){
        p.alignment=NSTextAlignmentRight;
        [self.entry[@"suffix"] drawInRect:NSMakeRect(w-104,mid-7,73,16) withAttributes:@{NSFontAttributeName:typeface(11,2),NSForegroundColorAttributeName:ink(1),NSParagraphStyleAttributeName:p}];
    }
    if(page==7 || selected || issue)drawIcon(selected?@"check":issue?@"warning":@"chevron-right",NSMakeRect(w-22,mid-7,14,14),selected?2:issue?4:13);
}
@end

void cloudy_directory(const void *p,size_t n,int y,int height) { @autoreleasepool {
    NSArray *rows=array([NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:p length:n] options:0 error:nil]);
    CGFloat inset=width<400?7:15,w=width-2*inset,h=width<400?49:55;
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(inset,y,w,height)];
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=YES;scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.autohidesScrollers=YES;
    AccountList *list=[[AccountList alloc] initWithFrame:NSMakeRect(0,0,w,0)];
    CGFloat top=0;
    for(NSDictionary *row in rows){
        if([row[@"section"] length]){
            NSTextField *heading=[NSTextField labelWithString:row[@"section"]];
            heading.frame=NSMakeRect(5,top+8,w-10,17);
            heading.textColor=ink(1);heading.font=typeface(12,1);[list addSubview:heading];top+=30;
        }
        AccountRow *button=[[AccountRow alloc] initWithFrame:NSMakeRect(0,top,w,h)];
        button.bordered=NO;button.entry=row;button.title=row[@"name"];
        button.target=host;button.action=@selector(tap:);button.tag=200+[row[@"index"] integerValue];
        button.toolTip=[NSString stringWithFormat:@"%@ · %@",row[@"name"],row[@"meta"]];
        [button setAccessibilityLabel:button.toolTip];[button setAccessibilityValue:[row[@"selected"] boolValue]?@"Selected":@""];
        [list addSubview:button];top+=h;
    }
    [list setFrameSize:NSMakeSize(w,top)];
    scroll.documentView=list;
    [root addSubview:scroll];
}}
