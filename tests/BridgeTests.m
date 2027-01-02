// Test a round trip with a unique disposable Keychain entry, an isolated
// defaults domain, and an in-process URL protocol. No Cloudflare credentials.
#define CLOUDY_TEST 1
#import "../macos/Bridge.m"
#include <assert.h>

static NSData *storedToken(void) { return readToken(@"analytics"); }

static const char *testID="0123456789abcdef0123456789abcdef";
static const char *legacyWatch="[{\"id\":\"0123456789abcdef0123456789abcdef\",\"name\":\"Work\",\"legacy\":true}]";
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
    }else if([url isEqual:[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%s/subscriptions",testID]]){
        assert([self.request.HTTPMethod isEqual:@"GET"] && !self.request.HTTPBody);
        status=fixtureMode==3?403:200;
        payload=@{@"success":@(status==200),@"result":@[]};
    }else{
        assert([self.request.HTTPMethod isEqual:@"GET"]);
        NSString *base=[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%s",testID];
        assert([url hasPrefix:base]);
        NSString *path=[url substringFromIndex:base.length];
        metadataReads++;
        NSString *time=[[NSISO8601DateFormatter new] stringFromDate:NSDate.date];
        id result=nil;
        if(fixtureMode==3)status=403;
        else if(fixtureMode==6)status=401;
        else if([path isEqual:@"/workers/scripts"]){
            result=fixtureMode==4?@[]:@[@{@"id":@"sample-api",@"tag":@"abc123",@"modified_on":time}];
        } else if([path isEqual:@"/builds/builds/latest?external_script_ids=abc123"]){
            result=@{@"builds":@{@"abc123":@{@"status":fixtureMode==5?@"queued":fixtureMode==0?@"running":@"stopped",
                @"created_on":time,@"stopped_on":time,@"build_outcome":fixtureMode==1?@"success":@"fail",
                @"build_trigger_metadata":@{@"branch":@"main",@"commit_message":@"discard this"}}}};
        } else if([path isEqual:@"/workers/scripts/sample-api/deployments?per_page=1"]){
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

static NSDictionary *projectPlan(NSDictionary *response,NSInteger status) {
    NSData *raw=[NSJSONSerialization dataWithJSONObject:response options:0 error:nil];
    NSData *plan=workersPlan(raw,status,epoch(@"2026-12-15T12:00:00Z"));
    NSDictionary *result=[NSJSONSerialization JSONObjectWithData:plan options:0 error:nil];
    assert(result.count==3 && result[@"kind"] && result[@"start"] && result[@"end"]);
    return result;
}
static NSData *fixtureJSON(id object) {
    return [NSJSONSerialization dataWithJSONObject:object options:0 error:nil];
}

static void testPageMetadata(void) {
    NSDictionary *deploy=@{@"environment":@"production",@"uses_functions":@YES,
        @"latest_stage":@{@"name":@"deploy",@"status":@"success",@"ended_on":@"2026-12-28T12:00:00.123Z"},
        @"deployment_trigger":@{@"metadata":@{@"branch":@"main",@"commit_message":@"sensitive-canary"}}};
    NSDictionary *project=@{@"name":@"shop",@"production_script_name":@"shop-production",
        @"subdomain":@"Shop.pages.dev",@"domains":@[@"shop.pages.dev",@"shop.example.net",@"user@bad.example",@"bad.example/path",NSNull.null],
        @"canonical_deployment":deploy,@"latest_deployment":@{@"environment":@"preview",
        @"latest_stage":@{@"name":@"build",@"status":@"failure"}},
        @"deployment_configs":@{@"production":@{@"env_vars":@{@"PRIVATE":@"sensitive-canary"},@"web_analytics_token":@"sensitive-canary"}}};
    NSDictionary *envelope=@{@"success":@YES,@"result":@[project],@"result_info":@{@"page":@1,@"total_pages":@2}};
    NSData *safe=pageMetadata(fixtureJSON(envelope),1);
    assert(safe && ![string(safe.bytes,safe.length) containsString:@"sensitive-canary"]);
    NSDictionary *catalog=[NSJSONSerialization JSONObjectWithData:safe options:0 error:nil];
    NSDictionary *row=[catalog[@"projects"] firstObject];
    assert([catalog[@"more"] boolValue] && [row[@"name"] isEqual:@"shop"]);
    assert(([row[@"hosts"] isEqual:@[@"shop.pages.dev",@"shop.example.net"]]));
    assert([row[@"functions"] intValue]==1 && [row[@"script"] isEqual:@"shop-production"]);
    assert([row[@"production"][@"branch"] isEqual:@"main"] && [row[@"production"][@"at"] integerValue]==1798459200);
    assert([row[@"latest"][@"status"] isEqual:@"failure"] && [row[@"latest"][@"environment"] isEqual:@"preview"]);
    assert(pageMetadata(fixtureJSON(@{@"success":@YES,@"result":project}),0));
    assert(!pageMetadata(fixtureJSON(envelope),2) && !pageMetadata(fixtureJSON(envelope),0));
    assert(!pageMetadata(fixtureJSON(@{@"success":@NO,@"result":@[project]}),1));
    assert(!pageMetadata(fixtureJSON(@{@"success":@YES,@"result":@[@{@"name":@"../escaped"}]}),1));
    assert(!pageHost(@"localhost") && !pageHost(@"a.-test.io") && !pageHost(@"a.co:80") && !pageHost(@"https://a.co"));
    assert(!pageProjectName(@"api?token") && !pageProjectName(@"-test") && pageProjectName(@"shop-123"));
}

static void testPlanDetection(void) {
    NSDictionary *empty=@{@"success":@YES,@"result":@[]};
    assert([projectPlan(empty,200)[@"kind"] isEqual:@1]);
    assert([projectPlan(empty,403)[@"kind"] isEqual:@0]);
    assert([projectPlan(empty,429)[@"kind"] isEqual:@3]);
    assert([projectPlan(@{},200)[@"kind"] isEqual:@3]);
    NSDictionary *partial=@{@"success":@YES,@"result":@[],@"result_info":@{@"total_pages":@2}};
    assert([projectPlan(partial,200)[@"kind"] isEqual:@3]);
    NSDictionary *zone=@{@"rate_plan":@{@"scope":@"zone",@"id":@"pro"},@"state":@"Paid"};
    NSDictionary *account=@{@"success":@YES,@"result":@[zone]};
    assert([projectPlan(account,200)[@"kind"] isEqual:@1]);
    NSMutableDictionary *sub=[@{@"state":@"Paid",@"rate_plan":@{@"id":@"WORKERS_PAID"},
        @"current_period_start":@"2026-12-01T10:00:00.000Z",@"current_period_end":@"2027-01-01T10:00:00Z",
        @"price":@10,@"id":@"do not forward"} mutableCopy];
    account=@{@"success":@YES,@"result":@[zone,sub]};
    NSDictionary *plan=projectPlan(account,200);
    assert([plan[@"kind"] isEqual:@2] && [plan[@"start"] integerValue]==epoch(sub[@"current_period_start"]));
    assert([plan[@"end"] integerValue]==epoch(sub[@"current_period_end"]));
    sub[@"current_period_end"]=@"2026-12-10T12:00:00Z";
    assert([projectPlan(account,200)[@"kind"] isEqual:@3]);
    sub[@"state"]=@"Expired";
    assert([projectPlan(account,200)[@"kind"] isEqual:@1]);
    sub[@"state"]=@"Paid";sub[@"rate_plan"]=@{@"id":@"workers_custom",@"is_contract":@YES};
    assert([projectPlan(account,200)[@"kind"] isEqual:@3]);
    assert([projectPlan(@{@"success":@YES,@"result":@[NSNull.null]},200)[@"kind"] isEqual:@3]);
}

static NSDictionary *activitySnapshot(void) {
    return [NSJSONSerialization JSONObjectWithData:activityData options:0 error:nil];
}

static void testEmptyCatalog(void) {
    // With analytics-only access, Cloudflare can return HTTP 200 and no
    // scripts. No build lookup occurred, even if a previous pass succeeded.
    monitor=[BuildMonitor new];
    monitor.automatic=YES;
    monitor.builds[@"sample"]=activityEntry(@"sample",Building,100,@"");
    [monitor consume:@[] job:@{@"kind":@"catalog"}];
    [monitor finish];
    NSDictionary *snapshot=activitySnapshot();
    assert([snapshot[@"empty_catalog"] isEqual:@YES] && [snapshot[@"checked"] isEqual:@0]);
    assert(![snapshot[@"rows"] count] && !iconState && !monitor.denied);
    assert(monitor.poll.fireDate.timeIntervalSinceNow>290);
    stopMonitoring();
}

static void testSuccessBadge(void) {
    NSInteger now=(NSInteger)NSDate.date.timeIntervalSince1970;
    for(int automatic=0;automatic<=1;automatic++){
        monitor=[BuildMonitor new];
        monitor.automatic=automatic;
        monitor.names=@{@"abc":@"api"};
        // Don't announce a deployment from before launch, even on refresh.
        monitor.deploys[@"api"]=activityEntry(@"api",Deployed,now-90,@"100% of traffic");
        [monitor publish];
        assert(!iconState && !monitor.expire);
        [monitor publish];
        assert(!iconState);
        NSDictionary *passed=@{@"name":@"api",@"state":@(Passed),@"at":@(now),@"started":@(now-15),@"detail":@"main"};
        monitor.builds[@"api"]=passed;
        [monitor finish];
        NSTimer *expiry=monitor.expire,*poll=monitor.poll;
        assert(iconState==Passed && expiry.valid && !!poll==automatic);
        assert(expiry.fireDate.timeIntervalSinceNow>4.8 && expiry.fireDate.timeIntervalSinceNow<=5);
        // Refreshing the same event must neither extend nor replay the tick.
        monitor.builds[@"api"]=passed.mutableCopy;
        [monitor publish];
        assert(monitor.expire==expiry);
        [expiry fire];
        assert(!iconState && !buildTip && !monitor.expire && monitor.poll==poll);
        assert([activitySnapshot()[@"rows"][0][@"state"] intValue]==Passed);
        [monitor publish];
        assert(!iconState && !monitor.expire);
        monitor.deploys[@"api"]=activityEntry(@"api",Deployed,now+1,@"100% of traffic");
        [monitor publish];
        expiry=monitor.expire;
        assert(iconState==Deployed && expiry.valid && expiry.fireDate.timeIntervalSinceNow<=5);
        monitor.builds[@"api"]=activityEntry(@"api",Building,now+2,@"main");
        [monitor publish];
        [expiry fire];
        assert(!expiry.valid && iconState==Building);
        stopMonitoring();
    }
}

static void testScopedHistory(void){
    BuildMonitor *work=[BuildMonitor new],*personal=[BuildMonitor new];
    work.account=@"work-id";work.label=@"Work";personal.account=@"home-id";personal.label=@"Personal";
    work.names=personal.names=@{@"tag":@"api"};
    NSInteger now=(NSInteger)NSDate.date.timeIntervalSince1970;
    work.builds[@"api"]=activityEntry(@"api",Building,now-10,@"main");
    personal.builds[@"api"]=activityEntry(@"api",Failed,now,@"test");
    monitors=@[work,personal];monitor=work;
    cloudy_scope("home-id",7);
    assert(iconState==Building && [buildTip isEqual:@"Work · api · Building"]);
    NSArray *rows=activitySnapshot()[@"rows"];
    // The Blood decoder accepts a JSON boolean, not a boxed integer.
    assert(CFGetTypeID((__bridge CFTypeRef)activitySnapshot()[@"empty_catalog"])==CFBooleanGetTypeID());
    assert(rows.count==1 && [rows[0][@"account"] isEqual:@"Personal"] && [rows[0][@"account_id"] isEqual:@"home-id"]);
    cloudy_scope("",0);
    assert([activitySnapshot()[@"rows"] count]==2);
    personal.problem=@"Denied";personal.denied=YES;
    [personal publish];
    assert([activitySnapshot()[@"rows"] count]==1 && iconState==Building);
    stopMonitoring();
}

static void testActivity(void) {
    NSDictionary *queued=buildEntry(@"api",@{@"status":@"queued",@"created_on":@"2026-03-01T00:00:00.123Z"});
    assert([queued[@"state"] integerValue]==Queued);
    NSMutableDictionary *build=[@{@"status":@"initializing",@"created_on":@"2026-03-01T00:00:00.123Z",
        @"initializing_on":@"2026-03-01T00:01:38.480Z",@"running_on":NSNull.null} mutableCopy];
    NSInteger started=epoch(build[@"initializing_on"]);
    assert([buildEntry(@"api",build)[@"at"] integerValue]==started);
    build[@"status"]=@"running";build[@"running_on"]=@"2026-03-01T00:01:45.379Z";
    assert([buildEntry(@"api",build)[@"at"] integerValue]==started);
    [build removeObjectForKey:@"initializing_on"];
    assert([buildEntry(@"api",build)[@"at"] integerValue]==epoch(build[@"running_on"]));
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
    cloudy_watch(legacyWatch,strlen(legacyWatch),0,1);assert(!monitor && metadataReads==0);
    cloudy_watch(legacyWatch,strlen(legacyWatch),1,0);
    assert(cloudy_event()==-4 && iconState==Building && metadataReads==3 && !monitor.poll);
    assert([buildTip isEqual:@"sample-api · Building"]);
    assert(![[[NSString alloc] initWithData:activityData encoding:NSUTF8StringEncoding] containsString:@"discard this"]);
    fixtureMode=1;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Deployed);
    fixtureMode=2;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Failed);
    fixtureMode=3;cloudy_watch(legacyWatch,strlen(legacyWatch),1,1);
    assert(cloudy_event()==-4 && !iconState && monitor.denied && !monitor.poll && monitor.problem.length);
    assert([activitySnapshot()[@"access_denied"] isEqual:@YES]);
    fixtureMode=6;cloudy_poll();
    assert(cloudy_event()==-4 && !monitor.poll && ![activitySnapshot()[@"access_denied"] boolValue]);
    assert([monitor.problem containsString:@"token"]);
    int before=metadataReads;
    fixtureMode=4;cloudy_poll();
    assert(cloudy_event()==-4 && metadataReads==before+1 && !iconState);
    assert([activitySnapshot()[@"empty_catalog"] isEqual:@YES]);
    fixtureMode=5;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Queued && [buildTip isEqual:@"sample-api · Queued"]);
    assert(![activitySnapshot()[@"empty_catalog"] boolValue] && ![activitySnapshot()[@"access_denied"] boolValue]);
    assert([activitySnapshot()[@"checked"] integerValue]>0);
    fixtureMode=0;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Building && monitor.poll);
    fixtureMode=1;cloudy_poll();
    assert(cloudy_event()==-4 && iconState==Deployed && [buildTip isEqual:@"sample-api · Deployed"]);
    cloudy_poll();cloudy_watch(legacyWatch,strlen(legacyWatch),0,0);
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
    cloudy_button("Update Now",strlen("Update Now"),22,344,100,28,6,19);
    CloudButton *ready=(CloudButton *)root.subviews.lastObject;
    assert(ready.enabled && [ready.toolTip containsString:updates.version]);
    assert([ready.toolTip containsString:@"restart Cloudy"]);
    cloudy_link_button("Activity history",strlen("Activity history"),"chevron-right",13,251,344,134,0,17);
    NSRect history=root.subviews.lastObject.frame;
    assert(NSMidY(ready.frame)==NSMidY(history) && NSMaxX(ready.frame)+10<=NSMinX(history));
    [ready sendAction:ready.action to:ready.target];
    assert(cloudy_event()==19);
    cloudy_restart();
    cloudy_restart();
    assert(cloudy_update_status()==2);
    cloudy_begin(380,1);
    cloudy_button("Updating…",strlen("Updating…"),22,344,100,28,6,0);
    CloudButton *pending=(CloudButton *)root.subviews.lastObject;
    assert(!pending.enabled && NSEqualRects(ready.frame,pending.frame));
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
    assert(installs==1);
    [updates updater:(id)[NSObject new] didAbortWithError:unavailable];
    assert(cloudy_event()==-6 && !cloudy_update_status());
    updates=nil;
}

static void testReleaseNotes(void) {
    NSUserDefaults *defaults=[[NSUserDefaults alloc] initWithSuiteName:keyService];
    assert(!pendingReleaseNote(defaults,12)); // Clean install
    assert(!pendingReleaseNote(defaults,12));
    assert(pendingReleaseNote(defaults,13));
    assert(pendingReleaseNote(defaults,13)); // Quit before presentation
    [defaults setInteger:13 forKey:presentedBuildKey];
    assert(!pendingReleaseNote(defaults,13) && !pendingReleaseNote(defaults,12));
    assert(pendingReleaseNote(defaults,14));
    [defaults removeObjectForKey:presentedBuildKey];
    [defaults setObject:[NSData data] forKey:profileKey];
    assert(pendingReleaseNote(defaults,13)); // Legacy connected profile
    [defaults removeObjectForKey:profileKey];
    [defaults setObject:[NSDate date] forKey:@"SULastCheckTime"];
    assert(pendingReleaseNote(defaults,13)); // Disconnected Sparkle user
    [defaults removePersistentDomainForName:keyService];
    assert(cloudy_upgraded()==0 && cloudy_read(6,NULL,0)>0);
}

static NSEvent *sliderMouse(WindowSlider *slider,NSEventType type,CGFloat step,CGFloat y) {
    NSPoint point=[slider convertPoint:NSMakePoint(16+36*step,y) toView:nil];
    return [NSEvent mouseEventWithType:type location:point modifierFlags:0 timestamp:0
        windowNumber:panel.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
}
static void testWindowSizing(void) {
    NSInteger locked=2;
    assert(magneticPosition(2.2,&locked)==2 && locked==2);
    assert(magneticPosition(2.3,&locked)>2 && locked<0);
    assert(magneticPosition(2.75,&locked)>2.75 && locked<0);
    assert(magneticPosition(2.88,&locked)==3 && locked==3);
    assert(magneticPosition(2.81,&locked)==3);
    assert(magneticPosition(2.5,&locked)==2.5 && locked<0);
    assert(magneticPosition(-1,&locked)==0 && magneticPosition(10,&locked)==9);
    cloudy_window_size(140);
    assert(scaleFor(NSMakeRect(0,0,370,594))*400<=358);
    cloudy_window_size(101);
    assert(requestedScale==1);
    cloudy_begin(533,0);
    cloudy_resize_row(100,0,93,100,266);
    assert(root.subviews.count==1);
    ResizeRow *row=(ResizeRow *)root.subviews.lastObject;
    assert([row.title isEqual:@"Resize"]);
    [row sendAction:row.action to:row.target];
    assert(cloudy_event()==93);
    cloudy_finish();
    cloudy_show();
    for(int i=0;i<10;i++) {
        int percent=60+i*10;
        cloudy_window_size(percent);
        cloudy_begin(589,0);
        cloudy_resize_row(percent,1,93,100,266);
        cloudy_finish();
        [panel displayIfNeeded];
        WindowSlider *slider=(WindowSlider *)root.subviews.lastObject;
        assert([slider isKindOfClass:WindowSlider.class] && panel.firstResponder==slider);
        assert([slider.accessibilityValue integerValue]==percent);
        CGFloat fit=MIN(percent/100.0,(NSWidth(availableFrame())-12)/400);
        assert(panel.visible && NSWidth(panel.frame)==floor(400*fit));
        assert(NSEqualSizes(viewport.frame.size,panel.frame.size));
        assert(fabs(NSWidth(root.bounds)-400)<.001 && fabs(NSHeight(root.bounds)-589)<.001);
        assert(NSContainsRect(availableFrame(),panel.frame));
        assert(NSWidth(root.frame)==floor(400*fit) && NSHeight(root.frame)==ceil(589*fit));
        NSRect before=panel.frame;
        int next=(i+1)%10;
        [NSApp postEvent:sliderMouse(slider,NSEventTypeLeftMouseUp,next,40) atStart:YES];
        [NSApp postEvent:sliderMouse(slider,NSEventTypeLeftMouseDragged,next+.1,17) atStart:YES];
        [slider mouseDown:sliderMouse(slider,NSEventTypeLeftMouseDown,i,17)];
        assert(NSEqualRects(before,panel.frame) && events.count==1);
        assert(cloudy_event()==100+next && slider.selected==next);
        if(next>0){
            [slider accessibilityPerformDecrement];assert(cloudy_event()==100+i);
            [slider accessibilityPerformIncrement];assert(cloudy_event()==100+next);
        }
        int key=next==9?123:124;
        NSEvent *arrow=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
            timestamp:0 windowNumber:panel.windowNumber context:nil characters:@"" charactersIgnoringModifiers:@""
            isARepeat:NO keyCode:key];
        [slider keyDown:arrow];
        assert(cloudy_event()==100+next+(key==123?-1:1));
        [NSApp postEvent:sliderMouse(slider,NSEventTypeLeftMouseUp,next,40) atStart:YES];
        [slider mouseDown:sliderMouse(slider,NSEventTypeLeftMouseDown,next,40)];
        assert(cloudy_event()==100+next);
        printf("Resize %d%%: %.0f x %.0f, drag and step passed.\n",percent,NSWidth(panel.frame),NSHeight(panel.frame));
        cloudy_begin(400,1);
        cloudy_art(0,0,400,204,3); // Dashboard header ends between pixels at most sizes.
        cloudy_label("Requests",8,22,12,100,12,1,0,0);
        double values[]={0,80,20};
        cloudy_plot(values,3,18,100,364,79,0,900);
        cloudy_finish();
        [panel displayIfNeeded];
        [root updateLayer];
        CloudPlot *plot=(CloudPlot *)root.subviews.lastObject;
        assert(plot.peak==80 && plot.hover==-1 && root.layer.contents);
        // Verify lazy accessibility readout materialization and BGRA orange chart pixels.
        BOOL foundLabel=NO;
        for(id child in root.accessibilityChildren)
            if([[child accessibilityLabel] isEqual:@"Requests"])foundLabel=YES;
        assert(foundLabel);
        {
            IOSurfaceRef surf=(__bridge IOSurfaceRef)root.layer.contents;
            IOSurfaceLock(surf,kIOSurfaceLockReadOnly,NULL);
            const uint8_t *px=IOSurfaceGetBaseAddress(surf);
            size_t bpr=IOSurfaceGetBytesPerRow(surf), sw=IOSurfaceGetWidth(surf), sh=IOSurfaceGetHeight(surf);
            // The bare left margin must stay opaque across the header/body boundary.
            for(size_t ry=0;ry<sh;ry++)assert(px[ry*bpr+3]==255);
            int orange=0;
            for(size_t ry=sh/4;ry<sh/2;ry++)for(size_t rx=0;rx<sw;rx++){
                const uint8_t *p=px+ry*bpr+rx*4; // BGRA
                if(p[2]>220 && p[1]>60 && p[1]<140 && p[0]<60)orange++;
            }
            IOSurfaceUnlock(surf,kIOSurfaceLockReadOnly,NULL);
            assert(orange>20);
        }
        assert(skyImage && fabs(CGImageGetWidth(skyImage)-NSWidth(root.frame)*panel.backingScaleFactor)<=1);
        CGImageRef header=CGImageRetain(skyImage);
        [root updateLayer];
        assert(skyImage==header);
        CGImageRelease(header);
        NSPoint middle=[plot pointAt:1];
        assert(NSEqualPoints(middle,NSMakePoint(182,5)));
        NSEvent *hover=[NSEvent mouseEventWithType:NSEventTypeMouseMoved
            location:[plot convertPoint:middle toView:nil] modifierFlags:0 timestamp:0
            windowNumber:panel.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
        [plot mouseMoved:hover];
        assert(plot.hover==1);
        [panel displayIfNeeded];
        [plot mouseExited:hover];
        assert(plot.hover==-1);
    }
    // A tall document scrolls vertically inside the display and returns to
    // the top when navigating to a different page.
    cloudy_begin(cloudy_available()+300,4);
    cloudy_finish();
    assert(NSHeight(root.frame)>NSHeight(panel.frame) && NSContainsRect(availableFrame(),panel.frame));
    [root scrollRectToVisible:NSMakeRect(20,NSHeight(root.bounds)-50,360,50)];
    assert(viewport.contentView.bounds.origin.y>0);
    cloudy_window_size(100);
    cloudy_begin(533,0);
    assert(viewport.contentView.bounds.origin.y==0);
    dismissPanel();
    assert(!skyImage && !badgeImage && !chartStrokeBuf && !menuPool.count && !plotPool.count && !switchPool.count);
}

static NSEvent *scrollMouse(NSView *view,NSEventType type,NSPoint point) {
    return [NSEvent mouseEventWithType:type location:[view convertPoint:point toView:nil]
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.windowNumber
        context:nil eventNumber:0 clickCount:1 pressure:1];
}

static void testScrollbars(void) {
    cloudy_window_size(100);
    cloudy_viewport(360);
    cloudy_begin(900,6);
    const char *rows="[{\"name\":\"Work\",\"meta\":\"Free\",\"index\":0},{\"name\":\"Personal\",\"meta\":\"Pro\",\"index\":1},"
                     "{\"name\":\"Studio\",\"meta\":\"Pro\",\"index\":2},{\"name\":\"Tools\",\"meta\":\"Free\",\"index\":3}]";
    cloudy_directory(rows,strlen(rows),80,110);
    CloudScrollView *directory=(CloudScrollView *)root.subviews.lastObject;
    cloudy_finish();cloudy_show();
    [panel displayIfNeeded];
    NSRect window=panel.frame, canvas=root.frame;
    for(CloudScrollView *scroll in @[viewport,directory]){
        BOOL outer=scroll==viewport;
        CloudThumb *thumb=scroll.thumb;
        assert(thumb && !scroll.hasVerticalScroller && NSWidth(scroll.contentView.frame)==NSWidth(scroll.bounds));
        assert(NSWidth(thumb.frame)==14 && NSHeight(thumb.frame)==(outer?131:49));
        assert(NSMaxX(thumb.frame)==NSWidth(scroll.bounds) && NSMinY(thumb.frame)==(outer?16:6));
        NSRect hit=[thumb convertRect:thumb.bounds toView:viewport];
        assert(NSContainsRect(viewport.bounds,hit));
        if(!outer)assert(!NSIntersectsRect(hit,viewport.thumb.frame));
        NSPoint center=[viewport convertPoint:NSMakePoint(NSMidX(hit),NSMidY(hit)) toView:viewport.superview];
        assert([viewport hitTest:center]==thumb);
        scroll.scrollerStyle=NSScrollerStyleLegacy;
        assert(thumb.bar.opacity==1 && NSWidth(thumb.bar.frame)==3);
        assert(NSMaxX(thumb.bar.frame)==9 && NSWidth(scroll.contentView.frame)==NSWidth(scroll.bounds));
        scroll.scrollerStyle=NSScrollerStyleOverlay;
        assert(thumb.bar.opacity==0);
        NSPoint grab=NSMakePoint(NSMidX(thumb.frame),NSMinY(thumb.frame)+8);
        NSEvent *press=scrollMouse(scroll,NSEventTypeLeftMouseDown,grab);
        [thumb mouseEntered:press];
        assert(thumb.bar.opacity==1 && NSWidth(thumb.bar.frame)==5 && NSMaxX(thumb.bar.frame)==9);
        [panel sendEvent:press];
        [thumb mouseExited:press];
        assert(NSWidth(thumb.bar.frame)==5);
        grab.y=NSHeight(scroll.bounds);
        [panel sendEvent:scrollMouse(scroll,NSEventTypeLeftMouseDragged,grab)];
        assert([thumb.accessibilityValue doubleValue]==1 && NSMaxY(thumb.frame)==NSHeight(scroll.bounds)-(outer?16:6));
        assert(NSMinY((outer?directory:viewport).contentView.bounds)==0);
        grab.y=-10;
        [panel sendEvent:scrollMouse(scroll,NSEventTypeLeftMouseDragged,grab)];
        [panel sendEvent:scrollMouse(scroll,NSEventTypeLeftMouseUp,grab)];
        assert([thumb.accessibilityValue doubleValue]==0 && NSWidth(thumb.bar.frame)==3);
        assert([thumb.bar animationForKey:@"fade"] && [scroll accessibilityVerticalScrollBar]==thumb);
        [thumb setAccessibilityValue:@.5];
        assert(fabs([thumb.accessibilityValue doubleValue]-.5)<.001);
        [thumb setAccessibilityValue:@0];
        CGFloat start=NSMinY(thumb.frame);
        CGEventRef wheel=CGEventCreateScrollWheelEvent(NULL,kCGScrollEventUnitPixel,1,-36);
        [scroll scrollWheel:[NSEvent eventWithCGEvent:wheel]];
        CFRelease(wheel);
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.1]];
        assert(NSMinY(scroll.contentView.bounds)>0 && NSMinY(thumb.frame)>start);
        assert(NSMinY((outer?directory:viewport).contentView.bounds)==0);
        [thumb setAccessibilityValue:@0];
        assert(NSEqualRects(window,panel.frame) && NSEqualRects(canvas,root.frame));
    }
    cloudy_begin(360,1);cloudy_finish();
    assert(!viewport.thumb && !viewport.hasVerticalScroller && NSEqualRects(window,panel.frame));
    dismissPanel();
}

static void testGeneralControls(void) {
    cloudy_begin(533,0);
    const char *tabs="General|Cloudflare accounts";
    cloudy_segment(tabs,strlen(tabs),22,67,356,0,89);
    CloudSegments *tab=(CloudSegments *)root.subviews.lastObject;
    assert(tab.segmentCount==2 && tab.selectedSegment==0 && [tab.accessibilityLabel isEqual:@"Settings"]);
    tab.selectedSegment=1;
    [tab sendAction:tab.action to:tab.target];
    assert(cloudy_event()==90);
    const char *names="System|Light|Dark";
    cloudy_select(names,strlen(names),208,124,172,0,85);
    NSPopUpButton *appearance=(NSPopUpButton *)root.subviews.lastObject;
    assert(appearance.numberOfItems==3 && [appearance.title isEqual:@"System"]);
    for(int i=0;i<3;i++){
        [appearance selectItemAtIndex:i];
        [appearance sendAction:appearance.action to:appearance.target];
        assert(cloudy_event()==85+i);
    }
    cloudy_begin(533,0);
    cloudy_select(names,strlen(names),208,168,172,1,85);
    assert(root.subviews.lastObject==appearance && [appearance.title isEqual:@"Light"] && NSMinY(appearance.frame)==168);
    const char *workers="Icon only|Worker requests",*pages="Icon only|Page views|Function requests";
    cloudy_select(workers,strlen(workers),208,212,172,1,50);
    cloudy_begin(533,0);
    cloudy_select(pages,strlen(pages),208,212,172,2,50);
    NSPopUpButton *menu=(NSPopUpButton *)root.subviews.lastObject;
    assert([menu.title isEqual:@"Function requests"] && [menu.itemTitles[1] isEqual:@"Page views"]);
    [menu sendAction:menu.action to:menu.target];
    assert(cloudy_event()==52);
    cloudy_begin(533,0);
    cloudy_select(workers,strlen(workers),208,212,172,1,50);
    assert([[(NSPopUpButton *)root.subviews.lastObject title] isEqual:@"Worker requests"]);
    for(int active=0;active<2;active++){
        cloudy_toggle("Build status",12,365,active,80);
        NSSwitch *toggle=(NSSwitch *)root.subviews.lastObject;
        assert(toggle.state==active && NSMaxY(toggle.frame)<431);
        [toggle sendAction:toggle.action to:toggle.target];
        assert(cloudy_event()==80+!active);
        [toggle removeFromSuperview];
    }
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
            cloudy_input(testID,32,100,2);
            assert(account.hidden && secret.hidden);
            cloudy_input(testID,32,100,1);
            assert(!account.hidden && !secret.hidden);
            assert([account.stringValue isEqual:@"draft account"] && [secret.stringValue isEqual:@"draft token"]);
        }
        [panel selectNextKeyView:nil];
        // A saved ID can be copied but changing accounts requires Add account.
        assert(!account.editable && account.selectable);
        assert(secret.currentEditor);
        assert([panel makeFirstResponder:account]);
        [account selectText:nil];
        assert(account.currentEditor.selectedRange.length==account.stringValue.length);
        dismissPanel();
        if (!pass) {
            prepareStartupGuide();
            [host backToApp:nil];
            assert(!startupGuide && panel.visible && cloudy_event()==-3);
            assert(!account.currentEditor && !secret.currentEditor);
            dismissPanel();
        }
    }
    cloudy_clear();
}

static void testTokenGuide(void) {
    prepareGuide();
    NSMutableDictionary<NSString *,NSTextField *> *labels=[NSMutableDictionary new];
    for(NSView *view in guide.contentView.subviews) {
        if(![view isKindOfClass:NSTextField.class])continue;
        NSTextField *label=(NSTextField *)view;
        labels[label.stringValue]=label;
    }
    NSTextField *group=labels[@"Developer Platform"],*resource=labels[@"Workers"],*choice=labels[@"Metadata Read"];
    assert(group && resource && choice && labels[@"Optional · Builds"]);
    assert(NSMaxY(group.frame)<NSMinY(resource.frame));
    assert(NSMaxX(resource.frame)<NSMinX(choice.frame));
    assert(fabs(NSMidY(resource.frame)-NSMidY(choice.frame))<2);
    assert([choice.stringValue sizeWithAttributes:@{NSFontAttributeName:choice.font}].width<=NSWidth(choice.frame));
    assert([choice.accessibilityLabel containsString:@"Workers, Metadata Read selected"]);
    assert(labels[@"Account Analytics"] && labels[@"Billing"] && labels[@"Optional · Pages"]);
    NSTextField *pages=labels[@"Cloudflare Pages"];
    assert(pages && [pages.stringValue sizeWithAttributes:@{NSFontAttributeName:pages.font}].width<=NSWidth(pages.frame));
    BOOL readSelected=NO,editOff=NO;
    for(NSView *view in guide.contentView.subviews) {
        if(![view isKindOfClass:NSTextField.class] || fabs(NSMidY(view.frame)-NSMidY(pages.frame))>=2)continue;
        NSTextField *label=(NSTextField *)view;
        if([label.stringValue isEqual:@"Read"])readSelected=[label.accessibilityLabel containsString:@"Cloudflare Pages, Read selected"];
        if([label.stringValue isEqual:@"Edit"])editOff=[label.accessibilityLabel isEqual:@"Edit unchecked"];
    }
    assert(readSelected && editOff);
}

static void testStartupGuide(void) {
    // Never change the test user's login items or launch System Settings.
    assert(capturing && !startupGuide);
    cloudy_startup();
    assert(!startupGuide);
    prepareStartupGuide();
    assert(startupGuide.floatingPanel && !startupGuide.hidesOnDeactivate);
    StartupDragView *tile=nil;
    for(NSView *view in startupGuide.contentView.subviews)
        if([view isKindOfClass:StartupDragView.class])tile=(StartupDragView *)view;
    assert(tile && [tile acceptsFirstMouse:nil]);
    assert(!tile.appURL && ![tile dragItemAtPoint:NSZeroPoint]);
    NSURL *url=[NSURL fileURLWithPath:@"/Applications/Cloudy.app" isDirectory:YES];
    tile.appURL=url;
    NSDraggingItem *drag=[tile dragItemAtPoint:NSMakePoint(50,38)];
    assert([drag.item isEqual:url] && NSWidth(drag.draggingFrame)==64);
    // Inspect the drag payload without asking the pasteboard server for access
    // to the user's actual installation.
    assert([[drag.item pasteboardPropertyListForType:NSPasteboardTypeFileURL] isEqual:url.absoluteString]);
    NSDragOperation mask=startupOperations(NSDraggingContextOutsideApplication);
    assert((mask&NSDragOperationCopy) && !(mask&(NSDragOperationDelete|NSDragOperationMove)));
    assert(startupOperations(NSDraggingContextWithinApplication)==NSDragOperationNone);
    for (NSNumber *value in @[@(SMAppServiceStatusEnabled),@(SMAppServiceStatusRequiresApproval),
                              @(SMAppServiceStatusNotRegistered),@(SMAppServiceStatusNotFound)]) {
        SMAppServiceStatus state=value.integerValue;
        BOOL on=state==SMAppServiceStatusEnabled, pending=state==SMAppServiceStatusRequiresApproval;
        showStartupStatus(state);
        StartupCard *card=(StartupCard *)startupGuide.contentView;
        assert(card.loginStatus==state);
        StartupDragView *badge=nil;
        for(NSView *view in card.subviews)
            if([view isKindOfClass:StartupDragView.class])badge=(StartupDragView *)view;
        assert(badge && badge.added==on);
        NSString *hint=on?@"Added to Login Items":pending?@"Approval required":@"Drag to Open at Login";
        assert([badge.accessibilityHelp isEqual:hint]);
        if(on || pending)assert(!badge.appURL && ![badge dragItemAtPoint:NSZeroPoint]);
        cloudy_begin(660,0);
        cloudy_startup_row(419,88);
        StartupRow *row=(StartupRow *)root.subviews.lastObject;
        assert(row.enabled && row.loginStatus==SMAppServiceStatusNotRegistered);
        row.loginStatus=state;
        NSString *action=on?@"Manage Login Items":pending?@"Review Login Items":@"Open at Login";
        assert([row.title isEqual:action] && [row.accessibilityLabel containsString:action]);
        assert([row sendAction:row.action to:row.target] && cloudy_event()==88);
    }
    closeGuide();
    assert(!startupGuide);
}

static void testEpochAndDirectory(void) {
    assert(epoch(@"2026-12-01T10:00:00.000Z")==1796119200);
    assert(epoch(@"2026-12-01T10:00:00Z")==1796119200);
    assert(epoch(@"2026-12-01T15:30:00+05:30")==1796119200);
    assert(epoch(@"2026-12-01T06:00:00-04:00")==1796119200);
    assert(epoch(@"2024-02-29T00:00:00Z")==1709164800);
    assert(epoch(@"2026-02-29T00:00:00Z")==0);
    assert(epoch(@"2026-12-01T10:00:00Zextra")==0);
    assert(epoch(@"")==0 && epoch(NSNull.null)==0 && epoch(@123)==0);
    // Virtualized account directory maps filtered rows, tooltips and AX press.
    cloudy_begin(400,6);
    const char *dir="[{\"index\":4,\"name\":\"Pinned\",\"meta\":\"Paid · 3 Workers\",\"suffix\":\"•••• 0004\",\"selected\":true,\"issue\":false,\"section\":\"Pinned\"},"
                    "{\"index\":9,\"name\":\"Other\",\"meta\":\"Free · 1 Worker\",\"suffix\":\"•••• 0009\",\"selected\":false,\"issue\":true,\"section\":\"Other accounts\"}]";
    cloudy_directory(dir,strlen(dir),100,200);
    NSScrollView *scroll=(NSScrollView *)root.subviews.lastObject;
    assert([scroll isKindOfClass:NSScrollView.class]);
    AccountList *list=(AccountList *)scroll.documentView;
    assert(list.rows.count==2 && list.headings.count==2);
    assert([list rowAtPoint:NSMakePoint(10,35)]==0 && [list rowAtPoint:NSMakePoint(10,120)]==1);
    assert([list rowAtPoint:NSMakePoint(-5,35)]==-1 && [list rowAtPoint:NSMakePoint(500,35)]==-1);
    assert([list acceptsFirstResponder] && [list becomeFirstResponder] && list.focused==0);
    NSEvent *down=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:0 context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:125];
    [list keyDown:down];
    assert(list.focused==1);
    NSEvent *enter=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:0 context:nil characters:@"\r" charactersIgnoringModifiers:@"\r" isARepeat:NO keyCode:36];
    [list keyDown:enter];
    assert(cloudy_event()==209);
    assert([list resignFirstResponder] && list.focused==-1);
    assert([[list view:list stringForToolTip:0 point:NSZeroPoint userData:(void *)1] isEqual:@"Other · Free · 1 Worker"]);
    NSArray *items=list.accessibilityChildren;
    assert(items.count==2 && [[items[1] accessibilityLabel] containsString:@"Other"]);
    assert([items[1] accessibilityPerformPress] && cloudy_event()==209);
    // Single-point plot must ignore mouseMoved without crashing.
    CloudPlot *tiny=[[CloudPlot alloc] initWithFrame:NSMakeRect(0,0,212,67)];
    double one=5.0; tiny.values=[NSData dataWithBytes:&one length:sizeof(double)]; tiny.hover=-1;
    [tiny mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:0 pressure:0]];
    assert(tiny.hover==-1);
}

static void testDarkRefreshLayer(void) {
    cloudy_appearance(2);
    cloudy_begin(380,1);
    cloudy_symbol("refresh",7,"Refresh",7,321,15,17,0,2);
    CloudButton *btn=(CloudButton *)root.subviews.lastObject;
    btn.wantsLayer=YES;
    CALayer *layer=refreshLayer(btn,@"refresh",0);
    CGImageRef cg=(__bridge CGImageRef)layer.contents;
    assert(cg && CGImageGetWidth(cg)>=18);
    size_t w=CGImageGetWidth(cg),h=CGImageGetHeight(cg);
    uint8_t *px=calloc(w*h,4);
    CGContextRef c=CGBitmapContextCreate(px,w,h,8,w*4,srgbSpace(),(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGContextDrawImage(c,CGRectMake(0,0,w,h),cg);CGContextRelease(c);
    int bright=0;
    for(size_t i=0;i<w*h;i++)if(px[i*4+3]>128 && px[i*4]>200)bright++;
    free(px);
    assert(bright>10);
    cloudy_appearance(0);
}

static CloudSegments *renderSegments(int code,int selection) {
    const char *options=code==89?"General|Cloudflare accounts":"Workers|Pages|Both";
    cloudy_begin(170,code==89?0:selection==1?12:13);
    cloudy_segment(options,strlen(options),22,56,356,selection,code);
    cloudy_finish();
    return (CloudSegments *)root.subviews.lastObject;
}

static void testSegmentSlide(int code,int destination,int reverse) {
    CloudSegments *control=renderSegments(code,0);
    assert(control.selectedSegment==0 && !control.sliding);
    assert(glyph(@"bolt") && glyph(@"window") && glyph(@"layers") && glyph(@"chart-bar-trend-up") && glyph(@"cloudflare") && glyph(@"cloudflareworkers"));
    cloudy_show();
    control.selectedSegment=destination;
    [control sendAction:control.action to:control.target];
    assert(cloudy_event()==code+destination && previousSegment==0);
    assert(renderSegments(code,destination)==control && control.selectedSegment==destination);
    if(motion()){
        assert(control.sliding);
        NSDate *limit=[NSDate dateWithTimeIntervalSinceNow:0.5];
        while(control.sliding && control.position<0.1 && limit.timeIntervalSinceNow>0)
            [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
        assert(control.position>0 && control.position<destination);
        CGFloat mid=control.position;
        assert(renderSegments(code,destination)==control && control.sliding && control.position==mid);
        control.selectedSegment=reverse;
        [control sendAction:control.action to:control.target];
        assert(cloudy_event()==code+reverse && previousSegment==mid);
        assert(renderSegments(code,reverse)==control && control.sliding);
        assert(fabs(control.position-mid)<.001);
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.4]];
        assert(!control.sliding && control.selectedSegment==reverse && fabs(control.position-reverse)<.001);
    }else assert(!control.sliding);
    dismissPanel();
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

static void testPanelPlacement(void) {
    NSRect screen=NSMakeRect(0,56,2560,1354);
    NSSize size=NSMakeSize(400,769);
    // Right after launch NSStatusItem.button.window exists at (0, 0, w, 0) or (0, -30, w, 30).
    // Never anchor to the top-left corner; fall back to top-right until placed in the menu bar.
    NSRect unplaced=panelFrameFor(screen,NSMakeRect(0,0,34,0),YES,NSZeroRect,NO,size);
    assert(unplaced.origin.x==2154 && NSMaxY(unplaced)==1404);
    NSRect moving=panelFrameFor(screen,NSMakeRect(0,-30,34,30),YES,NSZeroRect,NO,size);
    assert(moving.origin.x==2154 && NSMaxY(moving)==1404);
    // Once WindowServer places the status item in the menu bar, center directly underneath it.
    NSRect placed=panelFrameFor(screen,NSMakeRect(1683,1410,34,30),YES,NSZeroRect,NO,size);
    assert(placed.origin.x==1500 && NSMaxY(placed)==1404);
    // Secondary display to the left of main screen (negative X coordinates).
    NSRect leftScreen=NSMakeRect(-1920,0,1920,1055);
    NSRect leftPlaced=panelFrameFor(leftScreen,NSMakeRect(-500,1055,34,25),YES,NSZeroRect,NO,size);
    assert(leftPlaced.origin.x==-683 && NSMaxY(leftPlaced)==1049);
    NSRect leftClamped=panelFrameFor(leftScreen,NSMakeRect(-200,1055,34,25),YES,NSZeroRect,NO,size);
    assert(leftClamped.origin.x==-406 && NSMaxY(leftClamped)==1049);
    // Visible panel stays anchored when the status item width changes.
    NSRect steady=panelFrameFor(screen,NSMakeRect(1620,1410,96,30),YES,placed,YES,size);
    assert(steady.origin.x==1500 && NSMaxY(steady)==1404);
}

int main(void) { @autoreleasepool {
    // The test binary has its own defaults domain. Never replace an existing profile.
    keyService=[@"app.cloudy.tests." stringByAppendingString:NSUUID.UUID.UUIDString];
    profileKey=keyService;
    assert(![NSUserDefaults.standardUserDefaults objectForKey:profileKey]);
    cloudy_start();
    assert(capturing);
    testGeneralControls();
    testEpochAndDirectory();
    testPageMetadata();
    testPlanDetection();
    testEmptyCatalog();
    testTokenGuide();
    testStartupGuide();
    testUpdates();
    testReleaseNotes();
    testPanelPlacement();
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
    capturing=NO;
    testWindowSizing();
    testScrollbars();
    testSettingsFocus();
    testSegmentSlide(130,2,1);
    testSegmentSlide(89,1,0);
    testRefreshShortcut();
    testDarkRefreshLayer();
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
    cloudy_detect(testID,32,1);
    assert(cloudy_event()==-2 && cloudy_status()==200 && lookupToken && !secret.enabled);
    assert([[[NSJSONSerialization JSONObjectWithData:reply options:0 error:nil] objectForKey:@"kind"] isEqual:@1]);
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
    fixtureMode=3;
    cloudy_detect(testID,32,0);
    assert(cloudy_event()==-2 && cloudy_status()==403 && lookupToken);
    assert([[[NSJSONSerialization JSONObjectWithData:reply options:0 error:nil] objectForKey:@"kind"] isEqual:@0]);
    cloudy_send("{}",2,0);
    assert(cloudy_event()==-2 && cloudy_status()==200 && !lookupToken);
    fixtureMode=0;
    cloudy_detect(testID,32,0);
    NSUInteger cancelled=generation;
    cloudy_cancel();
    assert(!lookupToken && !reply);
    assert(!readTokenForRequest(@"analytics",YES,cancelled) && storedToken());
    // Saving, switching and removing an additional credential must not
    // touch the original legacy slot. Both use this test's isolated service.
    cloudy_route(testID,32,1);
    cloudy_input(testID,32,100,1);
    secret.stringValue=@"second-local-token";
    assert(cloudy_validate()==1 && cloudy_save("{}",2,1)==1);
    NSString *extra=[NSString stringWithUTF8String:testID];
    assert([readToken(extra) isEqual:[@"second-local-token" dataUsingEncoding:NSUTF8StringEncoding]]);
    assert([storedToken() isEqual:[@"cloudy-local-test" dataUsingEncoding:NSUTF8StringEncoding]]);
    assert(cloudy_remove("{}",2)==1 && !readToken(extra) && storedToken());
    cloudy_route("analytics",9,0);cloudy_clear();
    testScopedHistory();
    testSuccessBadge();
    testActivity();
    assert(cloudy_remove(NULL,0)==1);
    assert(!storedToken() && cloudy_read(0,NULL,0)==0);
    assert(saved && preferences && delivered && result==-2 && status==200);
    cloudy_send("{}",2,0);
    cloudy_cancel();
    cloudy_schedule(1);
    assert(cloudy_event()==-1);
    cloudy_schedule(0);
    puts("Native bridge passed: subscription detection and fallback, startup status and drag, Settings focus, refresh shortcut, input, request, Keychain, preferences, cancellation, timer, disconnect, optional build status, deployment checks, permission denial, silent updater failures, single-click restart.");
    return 0;
}}
