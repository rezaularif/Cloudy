// Test a round trip with a unique disposable Keychain entry, an isolated
// defaults domain, and an in-process URL protocol. No Cloudflare credentials.
#define CLOUDY_TEST 1
#import "../macos/Bridge.m"
#include <assert.h>

static const char *testID="0123456789abcdef0123456789abcdef";
static _Atomic int fixtureMode;
static _Atomic int metadataReads;
@interface FixtureProtocol : NSURLProtocol
@end
@implementation FixtureProtocol
+ (BOOL)canInitWithRequest:(NSURLRequest *)request { return YES; }
+ (NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)request { return request; }
- (void)startLoading {
    NSString *url=self.request.URL.absoluteString;
    NSDictionary *payload=@{};
    int status=200;
    if([url isEqual:@"https://api.cloudflare.com/client/v4/graphql"]){
        assert([self.request.HTTPMethod isEqual:@"POST"]);
    }else{
        assert([self.request.HTTPMethod isEqual:@"GET"]);
        NSString *base=[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%s",testID];
        assert([url hasPrefix:base]);
        NSString *path=[url substringFromIndex:base.length];
        metadataReads++;
        NSString *time=[[NSISO8601DateFormatter new] stringFromDate:NSDate.date];
        id result=nil;
        if(fixtureMode==3)status=403;
        else if([path isEqual:@"/workers/scripts"]){
            result=@[@{@"id":@"sample",@"tag":@"abc123",@"modified_on":time}];
        } else if([path isEqual:@"/builds/builds/latest?external_script_ids=abc123"]){
            result=@{@"builds":@{@"abc123":@{@"status":fixtureMode==0?@"running":@"stopped",
                @"created_on":time,@"stopped_on":time,@"build_outcome":fixtureMode==1?@"success":@"fail",
                @"build_trigger_metadata":@{@"branch":@"main",@"commit_message":@"discard this"}}}};
        } else if([path isEqual:@"/workers/scripts/sample/deployments?per_page=1"]){
            result=@{@"deployments":@[@{@"created_on":time,@"versions":@[@{@"percentage":@100}]}]};
        }else assert(0);
        payload=@{@"success":@(status==200),@"result":result?:NSNull.null};
    }
    assert([[self.request valueForHTTPHeaderField:@"Authorization"] isEqual:@"Bearer cloudy-local-test"]);
    NSHTTPURLResponse *response=[[NSHTTPURLResponse alloc] initWithURL:self.request.URL statusCode:status HTTPVersion:@"HTTP/1.1" headerFields:nil];
    [self.client URLProtocol:self didReceiveResponse:response cacheStoragePolicy:NSURLCacheStorageNotAllowed];
    [self.client URLProtocol:self didLoadData:[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil]];
    [self.client URLProtocolDidFinishLoading:self];
}
- (void)stopLoading {}
@end

static void testActivity(void) {
    NSDictionary *queued=buildEntry(@"api",@{@"status":@"queued",@"created_on":@"2026-03-01T00:00:00.123Z"});
    assert([queued[@"state"] integerValue]==Queued);
    assert(!buildEntry(@"api",@{@"status":@"other"}));
    assert(!deploymentEntry(@"api",@{@"versions":@[]}));
    NSDictionary *rollout=deploymentEntry(@"api",@{@"created_on":@"2026-03-01T00:00:01Z",
        @"versions":@[@{@"percentage":@10},@{@"percentage":@90}]});
    assert([rollout[@"state"] integerValue]==Rollout && [rollout[@"detail"] hasPrefix:@"10% / 90%"]);
    assert(statusEntry(@[rollout,queued],1)==queued);
    NSDictionary *failure=activityEntry(@"other",Failed,900,@"");
    assert(statusEntry(@[failure],2100)==failure && !statusEntry(@[failure],2700));
    assert(!statusEntry(@[activityEntry(@"api",Deployed,1000,@""),failure],1700));
    BuildMonitor *m=[BuildMonitor new];
    NSMutableArray *scripts=[NSMutableArray new];
    for(int i=0;i<42;i++) [scripts addObject:@{@"id":@(i).stringValue,@"tag":@(i).stringValue}];
    m.lastCheck=100000;
    [m consume:scripts job:@{@"kind":@"catalog"}];
    assert(m.jobs.count==3 && [m.jobs[0][@"tags"] count]==20 && [m.jobs[2][@"tags"] count]==2);
    [m.jobs removeAllObjects];m.builds[@"2"]=queued;m.lastCheck+=15;[m queueBuilds];
    assert(m.jobs.count==1 && [m.jobs[0][@"tags"] isEqual:@[@"2"]]);
    cloudy_watch(testID,32,0,1);assert(!monitor && metadataReads==0);
    cloudy_watch(testID,32,1,0);
    assert(cloudy_event()==-4 && iconState==Building && metadataReads==3 && !monitor.poll);
    assert([buildTip isEqual:@"sample · Building"]);
    assert(![[[NSString alloc] initWithData:activityData encoding:NSUTF8StringEncoding] containsString:@"discard this"]);
    fixtureMode=1;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Deployed);
    fixtureMode=2;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Failed);
    fixtureMode=3;cloudy_watch(testID,32,1,1);
    assert(cloudy_event()==-4 && !iconState && monitor.denied && !monitor.poll && monitor.problem.length);
    fixtureMode=0;cloudy_watch(testID,32,1,1);
    assert(cloudy_event()==-4 && iconState==Building && monitor.poll);
    cloudy_poll();cloudy_watch(testID,32,0,0);
    assert(!iconState && !monitor && !activityData && !events.count);
}
@interface TestRelease : NSObject
@end
@implementation TestRelease
- (NSString *)displayVersionString {return @"1.2.0";}
@end
static void testUpdates(void) {
    NSString *feed=@"https://github.com/rezaularif/Cloudy/releases/latest/download/appcast.xml";
    NSString *file=@"https://github.com/rezaularif/Cloudy/releases/download/v1.2.0/Cloudy.dmg";
    assert(validReleaseURL(feed,[NSURL URLWithString:file]));
    assert(!validReleaseURL(feed,[NSURL URLWithString:[file stringByAppendingString:@"?url=bad"]]));
    assert(!validReleaseURL(feed,[NSURL URLWithString:[file stringByReplacingOccurrencesOfString:@"rezaularif" withString:@"another"]]));
    assert(!validReleaseURL(feed,[NSURL URLWithString:[file stringByReplacingOccurrencesOfString:@"https:" withString:@"http:"]]));
    assert(!validReleaseURL(nil,nil));
    assert(!updates && !cloudy_update_status());
    updates=[CloudUpdates new];
    __block int acknowledgements=0,installs=0;
    NSError *unavailable=[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorNotConnectedToInternet userInfo:nil];
    [updates showUpdaterError:unavailable acknowledgement:^{acknowledgements++;}];
    [updates showUpdateNotFoundWithError:unavailable acknowledgement:^{acknowledgements++;}];
    cloudy_restart();
    assert(acknowledgements==2 && !events.count && !installs && !cloudy_update_status());
    id release=(id)[TestRelease new];
    BOOL staged=[updates updater:(id)[NSObject new] willInstallUpdateOnQuit:release immediateInstallationBlock:^{installs++;}];
    assert(staged && cloudy_event()==-6 && cloudy_update_status()==1);
    cloudy_begin(380,1);
    assert(glyph(@"inbox-arrow-down"));
    cloudy_button("Click to update",15,199,15,112,28,6,19);
    CloudButton *ready=(CloudButton *)root.subviews.lastObject;
    assert(ready.enabled && [ready.toolTip containsString:updates.version]);
    assert([ready.toolTip containsString:@"restart Cloudy"]);
    cloudy_symbol("refresh",7,"Refresh",7,321,15,17,0,2);
    assert(NSMaxX(ready.frame)+10<=NSMinX(root.subviews.lastObject.frame));
    [ready sendAction:ready.action to:ready.target];
    assert(cloudy_event()==19);
    cloudy_restart();
    cloudy_restart();
    assert(cloudy_update_status()==2);
    cloudy_begin(380,1);
    cloudy_button("Updating…",strlen("Updating…"),199,15,112,28,6,0);
    CloudButton *pending=(CloudButton *)root.subviews.lastObject;
    assert(!pending.enabled && NSEqualRects(ready.frame,pending.frame));
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
    assert(installs==1);
    [updates updater:(id)[NSObject new] didAbortWithError:unavailable];
    assert(cloudy_event()==-6 && !cloudy_update_status());
    updates=nil;
}

// Exercise AppKit's actual initial field editor on a recreated Settings panel.
// Only use local dummy fields, including an unsaved change in each one.
static void testSettingsFocus(void) {
    // A new connection should still start with the blank ID ready for typing.
    cloudy_begin(440,0);
    cloudy_input("",0,100,0);
    cloudy_finish();
    cloudy_show();
    assert(account.currentEditor);
    dismissPanel();
    cloudy_clear();
    for(int pass=0;pass<2;pass++) {
        cloudy_begin(440,0);
        cloudy_input(testID,32,100,1);
        cloudy_finish();
        cloudy_show();
        assert(panel.visible);
        assert(!account.currentEditor && !secret.currentEditor);
        if (pass) {
            assert([account.stringValue isEqual:@"draft account"]);
            assert([secret.stringValue isEqual:@"draft token"]);
        } else {
            account.stringValue=@"draft account";
            secret.stringValue=@"draft token";
        }
        [panel selectNextKeyView:nil];
        assert(account.currentEditor);
        [account.currentEditor insertTab:nil];
        assert(secret.currentEditor);
        assert([panel makeFirstResponder:account]);
        [account selectText:nil];
        assert(account.currentEditor.selectedRange.length==account.stringValue.length);
        dismissPanel();
    }
    cloudy_clear();
}

static void testRefreshShortcut(void) {
    cloudy_begin(380,1);
    cloudy_symbol("refresh",7,"Refresh",7,321,15,17,0,2);
    cloudy_finish();
    cloudy_show();
    CloudButton *button=(CloudButton *)root.subviews.lastObject;
    assert([button.toolTip containsString:@"⌘R"]);
    NSEvent *key=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagCommand timestamp:0 windowNumber:panel.windowNumber
        context:nil characters:@"r" charactersIgnoringModifiers:@"r" isARepeat:NO keyCode:15];
    assert([panel performKeyEquivalent:key]);
    assert(events.count==1 && cloudy_event()==2);
    button.enabled=NO;
    [panel performKeyEquivalent:key];
    assert(!events.count);
    dismissPanel();
}

int main(void) { @autoreleasepool {
    // The test binary has its own defaults domain. Never replace an existing profile.
    keyService=[@"app.cloudy.tests." stringByAppendingString:NSUUID.UUID.UUIDString];
    profileKey=keyService;
    assert(![NSUserDefaults.standardUserDefaults objectForKey:profileKey]);
    assert(cloudy_start()==2);
    testUpdates();
    assert(syncAnimation(NO).animations.count==2 && fabs(syncAnimation(NO).duration-1.2)<0.001);
    assert(syncAnimation(YES).animations.count==3 && syncAnimation(YES).duration==syncAnimation(NO).duration);
    cloudy_begin(380,1);
    cloudy_segment("30m|1h|24h|7d",13,214,72,164,2,30);
    CloudSegments *range=(CloudSegments *)root.subviews.lastObject;
    assert(range.segmentCount==4 && range.selectedSegment==2);
    range.selectedSegment=0;
    [range sendAction:range.action to:range.target];
    assert(cloudy_event()==30 && previousSegment==2);
    cloudy_finish();
    cloudy_begin(500,4);cloudy_search("",0,100);
    search.stringValue=@"worker";[host controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:search]];
    assert(cloudy_event()==-5 && cloudy_read(3,NULL,0)==6);
    cloudy_begin(451,4);assert(search.superview==root && [search.stringValue isEqual:@"worker"]);
    cloudy_begin(500,1);assert(!search && !root.subviews.count);
    mode=0;
    testSettingsFocus();
    testRefreshShortcut();
    cloudy_appearance(2);assert([NSApp.appearance.name isEqual:NSAppearanceNameDarkAqua]);
    cloudy_appearance(1);assert([NSApp.appearance.name isEqual:NSAppearanceNameAqua]);
    cloudy_appearance(0);assert(NSApp.appearance==nil);
    cloudy_caption("",0,"",0,1);
    cloudy_symbol("refresh",7,"Refresh",7,321,15,17,0,2);
    CloudButton *refresh=(CloudButton *)root.subviews.lastObject;
    assert(!refresh.enabled);
    if(motion()){
        CALayer *spinner=refresh.layer.sublayers.lastObject;
        assert([spinner animationForKey:@"refresh"] && NSEqualPoints(spinner.position,NSMakePoint(14,14)));
    }
    cloudy_symbol("gear",4,"Settings",8,355,15,17,0,3);
    assert(!NSIntersectsRect(refresh.frame,root.subviews.lastObject.frame));
    cloudy_link_button("View all 5",10,"chevron-right",13,256,100,130,0,4);
    assert(NSMaxX(root.subviews.lastObject.frame)==386 && NSWidth(root.subviews.lastObject.frame)<130);
    cloudy_caption("",0,"",0,0);
    [session invalidateAndCancel];
    NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.protocolClasses=@[FixtureProtocol.class];
    session=[NSURLSession sessionWithConfiguration:config delegate:host delegateQueue:nil];
    cloudy_begin(500,0);
    cloudy_input("",0,100,0);
    assert(cloudy_validate()==0);
    secret.stringValue=@"bad\nvalue";
    assert(cloudy_validate()==-1);
    secret.stringValue=@"cloudy-local-test";
    assert(cloudy_validate()==1);
    cloudy_send("{}",2,1);
    assert(cloudy_event()==-2 && cloudy_status()==200);
    assert(!storedToken());
    assert(cloudy_save("{}",2,1)==1);
    cloudy_clear();
    BOOL saved=[storedToken() isEqual:[@"cloudy-local-test" dataUsingEncoding:NSUTF8StringEncoding]];
    char out[2]={0};
    BOOL preferences=cloudy_read(0,out,2)==2 && memcmp(out,"{}",2)==0;
    cloudy_send("{}",2,2);
    assert(cloudy_event()==-2 && cloudy_status()==200);
    cloudy_send("{}",2,0);
    int result=cloudy_event();
    int status=cloudy_status();
    BOOL delivered=cloudy_read(2,out,2)==2 && memcmp(out,"{}",2)==0;
    testActivity();
    assert(cloudy_forget()==1);
    assert(!storedToken() && cloudy_read(0,NULL,0)==0);
    assert(saved && preferences && delivered && result==-2 && status==200);
    cloudy_send("{}",2,0);
    cloudy_cancel();
    cloudy_schedule(1);
    assert(cloudy_event()==-1);
    cloudy_schedule(0);
    puts("Native bridge passed: Settings focus, refresh shortcut, input, request, Keychain, preferences, cancellation, timer, disconnect, optional build status, deployment checks, permission denial, silent updater failures, single-click restart.");
    return 0;
}}
