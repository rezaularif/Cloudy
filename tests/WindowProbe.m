// Inspect only the preview PID passed by measure.sh. A headless process
// would understate memory, so require a visible dashboard-sized window.
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>

static BOOL visible(pid_t pid){
    NSArray *windows=CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly,kCGNullWindowID));
    for(NSDictionary *window in windows){
        if([window[(id)kCGWindowOwnerPID] intValue]!=pid)continue;
        NSDictionary *bounds=window[(id)kCGWindowBounds];
        if([bounds[@"Width"] intValue]>300 && [bounds[@"Height"] intValue]>200)return YES;
    }
    return NO;
}
static id attribute(id el,CFStringRef name){
    if(!el)return nil;
    CFTypeRef value=NULL;
    AXUIElementCopyAttributeValue((__bridge AXUIElementRef)el,name,&value);
    return CFBridgingRelease(value);
}
static BOOL press(id element,NSString *target,int depth){
    if(depth>10)return NO;
    NSString *role=attribute(element,kAXRoleAttribute);
    if(([role isEqual:@"AXButton"] || [role isEqual:@"AXRadioButton"]) &&
       ([attribute(element,kAXTitleAttribute) isEqual:target] ||
        [attribute(element,kAXDescriptionAttribute) isEqual:target])) {
        return AXUIElementPerformAction((__bridge AXUIElementRef)element,kAXPressAction)==kAXErrorSuccess;
    }
    for(id child in attribute(element,kAXChildrenAttribute))if(press(child,target,depth+1))return YES;
    return NO;
}
int main(int argc,const char **argv){ @autoreleasepool {
    if((argc!=2 && argc!=3) || atoi(argv[1])<2)return 2;
    pid_t pid=atoi(argv[1]);
    if(argc==3 && [@(argv[2]) isEqual:@"--visible"]){
        if(visible(pid))return 0;
        fprintf(stderr,"The dashboard closed during measurement. Run the test again.\n");
        return 1;
    }
    if(argc==3 && [@(argv[2]) isEqual:@"--hidden"])return visible(pid)?1:0;
    if(argc==3 && [@(argv[2]) isEqual:@"--dismiss"]){
        if(!visible(pid) || !AXIsProcessTrusted())return 1;
        id app=CFBridgingRelease(AXUIElementCreateApplication(pid));
        id menu=attribute(app,kAXExtrasMenuBarAttribute);
        id icon=[attribute(menu,kAXChildrenAttribute) firstObject];
        if(!icon || AXUIElementPerformAction((__bridge AXUIElementRef)icon,kAXPressAction)!=kAXErrorSuccess)return 1;
        for(int n=0;n<30 && visible(pid);n++)[NSThread sleepForTimeInterval:.1];
        return visible(pid)?1:0;
    }
    if(argc==3){
        if(!AXIsProcessTrusted()){fprintf(stderr,"Accessibility access needed for navigation tests.\n");return 1;}
        NSString *button=@(argv[2]);
        if(![@[@"Dashboard",@"All metrics",@"Activity history",@"Paid",@"Free"] containsObject:button])return 2;
        id app=CFBridgingRelease(AXUIElementCreateApplication(pid));
        for(id window in attribute(app,kAXWindowsAttribute))if(press(window,button,0))return 0;
        fprintf(stderr,"Could not press %s in preview.\n",argv[2]);return 1;
    }
    if(!visible(pid) && AXIsProcessTrusted()){
        // Earlier versions tried to present before their status item attached.
        id app=CFBridgingRelease(AXUIElementCreateApplication(pid));
        id menu=attribute(app,kAXExtrasMenuBarAttribute);
        id button=[attribute(menu,kAXChildrenAttribute) firstObject];
        if(button)AXUIElementPerformAction((__bridge AXUIElementRef)button,kAXPressAction);
        for(int n=0;n<30 && !visible(pid);n++)[NSThread sleepForTimeInterval:.1];
    }
    if(!visible(pid)){fprintf(stderr,"Preview window did not appear. Skipping measurements.\n");return 1;}
    puts("Confirmed preview window on screen.");
    return 0;
}}
