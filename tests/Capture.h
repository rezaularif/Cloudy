// Only linked into the isolated screenshot and stress harnesses.
void cloudy_capture(const void *s,size_t n) { @autoreleasepool {
    if (!capturing) return;
    NSString *name=string(s,n);
    if ([name isEqual:@"MenuStates"]) {
        // Render the actual status item artwork at menu-bar scale for QA.
        cloudy_begin(184,9);
        int order[]={0,Queued,Building,Passed,Rollout,Deployed,Failed,Cancelled,Skipped};
        for(int i=0;i<9;i++) {
            int state=order[i],x=10+130*(i%3),y=9+57*(i/3);
            NSString *title=state?phaseName(state):@"Monitoring";
            cloudy_shape(x,y,120,28,8,7);
            [root.strokes addObject:^(BOOL dark){
                (void)dark;
                if(state)[menuImage(state) drawInRect:NSMakeRect(x+21,y+5,27,18) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
                else drawIcon(@"cloud",NSMakeRect(x+28,y+5,18,18),0);
            }];
            cloudy_label("34.4K",5,x+53,y+5,55,13,3,0,0);
            cloudy_label(title.UTF8String,strlen(title.UTF8String),x,y+31,120,12,1,1,1);
        }
        cloudy_finish();
    }
    static NSWindow *window;
    if (!window) {
        window=[[NSWindow alloc] initWithContentRect:root.bounds styleMask:NSWindowStyleMaskBorderless
            backing:NSBackingStoreBuffered defer:NO];
        window.contentView=root;
    }
    [window setContentSize:root.frame.size];
    NSView *view=root;
    if([name isEqual:@"TokenGuide"]){prepareGuide();view=guide.contentView;}
    if([name isEqual:@"Startup"]){prepareStartupGuide();view=startupGuide.contentView;}
    if([name isEqual:@"StartupEnabled"]){
        prepareStartupGuide();showStartupStatus(SMAppServiceStatusEnabled);view=startupGuide.contentView;
    }
    if([name isEqual:@"SettingsEnabled"]){
        for(NSView *v in view.subviews)if([v isKindOfClass:StartupRow.class])
            ((StartupRow *)v).loginStatus=SMAppServiceStatusEnabled;
    }
    [view layoutSubtreeIfNeeded];
    // A visual gap between icons is insufficient if their hover regions
    // still overlap. Check the actual AppKit control frames on every screen.
    NSMutableArray<NSControl *> *controls=[NSMutableArray array];
    for(NSView *v in view.subviews) {
        if(![v isKindOfClass:NSControl.class] || v.hidden ||
           ([v isKindOfClass:NSTextField.class] && ![(NSTextField *)v isEditable]))continue;
        if(!NSContainsRect(view.bounds,v.frame)){
            NSLog(@"%@ has a control outside its bounds at %@",name,NSStringFromRect(v.frame));abort();
        }
        for(NSControl *other in controls)if(NSIntersectsRect(v.frame,other.frame)){
            NSLog(@"%@ has overlapping controls %@ and %@",name,NSStringFromRect(other.frame),NSStringFromRect(v.frame));abort();
        }
        [controls addObject:(NSControl *)v];
    }
    [view displayIfNeeded];
    NSBitmapImageRep *bmp=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bmp];
    NSString *file=[NSString stringWithFormat:@"build/%@%@.png",name,[NSProcessInfo.processInfo.arguments containsObject:@"--dark"] ? @"-dark" : @""];
    NSData *png=[bmp representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(!png.length || ![png writeToFile:file atomically:YES]){
        NSLog(@"Failed to write capture %@",file);abort();
    }
}}
