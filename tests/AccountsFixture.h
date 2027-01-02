// Linked only by stress.sh into a temporary test binary. No live profile,
// network or release update service is used.
#import <assert.h>
#import <mach/mach.h>
static _Atomic int failing,requestCount;
static NSInteger largestBatch;
static NSInteger sampleWorkers(NSInteger index){
    return index==1?128:index==2?24:index<=22?17:16;
}
static NSString *sampleID(NSInteger i){return [NSString stringWithFormat:@"%032ld",(long)i];}

@interface AccountFixture : NSURLProtocol
@end
@implementation AccountFixture
+ (BOOL)canInitWithRequest:(NSURLRequest *)request {(void)request;return YES;}
+ (NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)request {return request;}
- (void)startLoading {
    requestCount++;
    NSString *auth=[self.request valueForHTTPHeaderField:@"Authorization"];
    assert([auth hasPrefix:@"Bearer offline-"]);
    NSString *identifier=[auth substringFromIndex:15];
    NSInteger index=identifier.integerValue;
    assert(index>0 && index<=35);
    NSInteger status=200;
    NSDictionary *payload=@{@"success":@YES,@"result":@[]};
    if([self.request.HTTPMethod isEqual:@"POST"]){
        NSData *body=self.request.HTTPBody;
        if(!body){
            NSInputStream *stream=self.request.HTTPBodyStream;
            NSMutableData *data=[NSMutableData new];[stream open];uint8_t buffer[4096];NSInteger n;
            while((n=[stream read:buffer maxLength:sizeof buffer])>0)[data appendBytes:buffer length:n];
            [stream close];body=data;
        }
        NSDictionary *post=[NSJSONSerialization JSONObjectWithData:body options:0 error:nil];
        NSString *query=post[@"query"];
        if([query containsString:@"query CloudyPages"]){
            assert([query containsString:identifier]);
            BOOL web=[query containsString:@"rumPageloadEventsAdaptiveGroups"];
            NSString *name=[NSString stringWithFormat:@"project%ld",(long)index];
            NSString *key=web?[name stringByAppendingString:@".pages.dev"]:[name stringByAppendingString:@"-production"];
            assert([query containsString:key]);
            BOOL detail=![query containsString:@"key: "];
            NSDictionary *sum=web?@{@"visits":@7}:@{@"requests":@13,@"errors":@1,@"subrequests":@5};
            NSDictionary *slot=@{@"slot":@"2026-12-28T12:00:00Z"};
            NSDictionary *row=@{@"dimensions":detail?slot:@{@"key":key},@"count":@20,@"sum":sum};
            NSDictionary *chart=@{@"dimensions":slot,@"count":@20};
            NSDictionary *data=@{@"traffic":@[row],@"trend":@[chart],@"previous":@[@{@"count":@10,@"sum":sum}]};
            payload=@{@"data":@{@"viewer":@{@"accounts":@[data]}}};
            if((failing==-3 && web) || (failing==-4 && !web))status=403;
            if(index==1 && [query containsString:@"previous:"])payload=@{@"errors":@[@{@"message":@"older than retention"}]};
        }else if([self.request.URL.path hasSuffix:@"/analytics/sql"]){
            assert([self.request.URL.path containsString:identifier]);
            assert([query containsString:@"scriptName = $worker"] && [post[@"params"][@"worker"] isEqual:@"api-gateway"]);
            BOOL series=[query containsString:@"toStartOfInterval"];
            NSMutableArray *data=[NSMutableArray new];
            for(int j=0;j<(series?96:2);j++){
                NSInteger count=series?4000+7*j:840000/index;
                [data addObject:@{@"slot":@(series?1798460100-900*(96-j):j),
                    @"invocations":@(count),@"failed":@(1+j%4),@"canceled":@3,
                    @"duration":@(12450+j),@"cpu":@(1012+j),@"wall":@(13456+j),
                    @"starts":@11,@"startup":@(1321+j)}];
            }
            payload=@{@"data":data};
            if(failing==-2)status=403;
        }else{
            assert(query.length && [query containsString:identifier]);
            BOOL detail=[query containsString:@"scriptName: "];
            NSInteger count=sampleWorkers(index);
            NSMutableArray *workers=[NSMutableArray new];
            NSInteger total=0;
            for(NSInteger j=0;j<(detail?1:count);j++){
                NSString *name=j==0?@"api-gateway":j==1?@"image-resizer":j==2?@"storefront-production-long-worker-name":[NSString stringWithFormat:@"edge-worker-%ld",(long)j];
                NSInteger hits=(j==0?840000:400000)/(index*(j+1));total+=hits;
                [workers addObject:@{@"dimensions":@{@"scriptName":name},@"sum":@{@"requests":@(hits),@"errors":@(j%13)}}];
            }
            NSDictionary *sum=@{@"requests":@(total),@"errors":@22,@"subrequests":@(total/3),
                @"cpuTimeUs":@125000,@"responseBodySize":@8213,@"clientDisconnects":@1};
            NSDictionary *row=@{@"sum":sum,@"quantiles":@{@"cpuTimeP50":@2000,@"cpuTimeP99":@4000,@"wallTimeP50":@5000,@"wallTimeP99":@8000}};
            NSMutableArray *trend=[NSMutableArray new];
            NSISO8601DateFormatter *fmt=[NSISO8601DateFormatter new];
            for(int j=0;j<96;j++){
                NSString *slot=[fmt stringFromDate:[NSDate dateWithTimeIntervalSince1970:1798460400-900*(96-j)]];
                [trend addObject:@{@"dimensions":@{@"slot":slot},@"sum":@{@"requests":@(total*(5+j*7%16)/1200)}}];
            }
            NSDictionary *data=@{@"total":@[row],@"usage0":@[row],@"scripts":workers,@"trend":trend,@"events":@[],@"codes":@[]};
            payload=@{@"data":@{@"viewer":@{@"accounts":@[data]}}};
            if(index==failing || failing==-1)status=403;
            if(index==3 && [query containsString:@"responseBodySize"])payload=@{@"errors":@[@{@"message":@"unsupported field"}]};
        }
    }else{
        NSString *path=self.request.URL.path;
        assert([path containsString:identifier]);
        if([path containsString:@"/pages/projects"]){
            BOOL list=[path hasSuffix:@"/pages/projects"];
            BOOL second=[self.request.URL.query hasPrefix:@"page=2&"];
            NSInteger pages=index==1?2:1;
            NSString *name=[NSString stringWithFormat:@"project%ld",(long)index];
            if(!list)assert([path.lastPathComponent isEqual:name]);
            else assert([self.request.URL.query hasSuffix:@"per_page=10"]);
            NSDictionary *deployment=@{@"environment":@"production",@"uses_functions":@YES,
                @"latest_stage":@{@"status":@"success",@"name":@"deploy",@"ended_on":@"2026-12-28T12:00:00Z"}};
            NSDictionary *project=@{@"name":name,@"subdomain":[name stringByAppendingString:@".pages.dev"],
                @"canonical_deployment":deployment,@"latest_deployment":deployment,
                @"production_script_name":[name stringByAppendingString:@"-production"]};
            if(second)project=@{@"name":@"static-site",@"uses_functions":@NO,@"subdomain":@"static-site.pages.dev"};
            id result=list?@[project]:project;
            payload=@{@"success":@YES,@"result":result,@"result_info":@{@"page":second?@2:@1,@"total_pages":@(pages)}};
            if(index==failing || failing==-1)status=403;
        }else if([path hasSuffix:@"/workers/scripts"]){
            NSMutableArray *scripts=[NSMutableArray new];
            for(NSInteger j=0;j<sampleWorkers(index);j++){
                NSString *name=j?[NSString stringWithFormat:@"edge-worker-%ld",(long)j]:@"api-gateway";
                [scripts addObject:@{@"id":name,@"tag":[NSString stringWithFormat:@"tag%ld",(long)j]}];
            }
            payload=@{@"success":@YES,@"result":scripts};
            if(index==failing)status=403;
        }else if([path hasSuffix:@"/builds/builds/latest"]){
            NSArray *tags=[[[self.request.URL.query componentsSeparatedByString:@"="] lastObject] componentsSeparatedByString:@","];
            assert(tags.count<=20);
            NSMutableDictionary *builds=[NSMutableDictionary new];
            for(NSString *tag in tags)builds[tag]=@{@"status":@"running",@"created_on":@"2026-12-28T12:00:00Z"};
            payload=@{@"success":@YES,@"result":@{@"builds":builds}};
        }else assert([path hasSuffix:@"/subscriptions"]);
    }
    NSHTTPURLResponse *response=[[NSHTTPURLResponse alloc] initWithURL:self.request.URL statusCode:status HTTPVersion:@"HTTP/1.1" headerFields:nil];
    [self.client URLProtocol:self didReceiveResponse:response cacheStoragePolicy:NSURLCacheStorageNotAllowed];
    [self.client URLProtocol:self didLoadData:[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil]];
    [self.client URLProtocolDidFinishLoading:self];
}
- (void)stopLoading {}
@end

void cloudy_fixture(int step) { @autoreleasepool {
    if(step==0){
        keyService=[@"app.cloudy.stress." stringByAppendingString:NSUUID.UUID.UUIDString];profileKey=keyService;
        NSURLSessionConfiguration *config=NSURLSessionConfiguration.ephemeralSessionConfiguration;
        config.protocolClasses=@[AccountFixture.class];config.URLCache=nil;
        [session invalidateAndCancel];
        session=[NSURLSession sessionWithConfiguration:config delegate:host delegateQueue:nil];
        NSMutableArray *profiles=[NSMutableArray new];
        NSArray *names=@[@"Work",@"Personal",@"Northstar",@"Fieldnotes",@"Atlas Studio",@"Orbit Labs",@"Harbor"];
        for(int i=1;i<=34;i++){
            NSString *name=i<=7?names[i-1]:[NSString stringWithFormat:@"Account %d",i];
            [profiles addObject:@{@"id":sampleID(i),@"name":name,@"pinned":(i<=2 ? @YES : @NO),@"legacy":(i==1 ? @YES : @NO)}];
        }
        NSData *data=[NSJSONSerialization dataWithJSONObject:@{@"accounts":profiles,@"account":sampleID(1),@"refresh":@3} options:0 error:nil];
        [NSUserDefaults.standardUserDefaults setObject:data forKey:profileKey];
        capturing=NO;
    }else if(step==1){
        capturing=YES;
        NSApp.appearance=[NSAppearance appearanceNamed:[NSProcessInfo.processInfo.arguments containsObject:@"--dark"]?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];
    }
    else if(step==2){capturing=NO;}
    else if(step==3){
        assert(account.editable && !account.stringValue.length && !secret.stringValue.length);
        account.stringValue=sampleID(35);secret.stringValue=[@"offline-" stringByAppendingString:sampleID(35)];
        accountName.stringValue=@"Studio";
    }else if(step==4){
        assert(!account.editable && [account.stringValue isEqual:sampleID(35)]);
        accountName.stringValue=@"Renamed studio";
    }else if(step==5){
        assert(!readToken(sampleID(35)));
        [NSUserDefaults.standardUserDefaults removeObjectForKey:profileKey];
        printf("In-process API requests: %d, max analytics in flight: %ld\n",requestCount,(long)largestBatch);
        assert(largestBatch<=4 && largestBatch>1);
    }else if(step==6){
        struct task_vm_info info={0};mach_msg_type_number_t count=TASK_VM_INFO_COUNT;
        assert(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&info,&count)==KERN_SUCCESS);
        printf("Physical footprint: %.1f MiB\n",info.phys_footprint/1048576.0);fflush(stdout);
    }else if(step==7){search.stringValue=@"Personal";}
    else if(step==8){account.stringValue=sampleID(1);}
    else if(step==9){account.stringValue=sampleID(35);}
    else if(step==10){accountName.stringValue=@"Personal";}
    else if(step==11){accountName.stringValue=@"Studio";}
    else if(step==12){
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:6.0]];
        assert(panel.visible);printf("After settling: ");cloudy_fixture(6);
    }
    else if(step==13){largestBatch=MAX(largestBatch,(NSInteger)requests.count);}
    else if(step==14){assert(page==5 && search);}
    else if(step==15){failing=0;}
    else if(step==16){failing=19;}
    else if(step==17){failing=-1;}
    else if(step==18){accountName.stringValue=@"";}
    else if(step==19){
        assert(monitors.count==34 && runningMonitors==4);
        NSDate *end=[NSDate dateWithTimeIntervalSinceNow:12];
        while((runningMonitors || waiting.count || publishTimer) && end.timeIntervalSinceNow>0){
            assert(runningMonitors<=4);
            [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
        }
        assert(!runningMonitors && !waiting.count && !publishTimer);
        NSInteger builds=0;
        for(BuildMonitor *m in monitors)builds+=m.builds.count;
        assert(builds==684-sampleWorkers(19) && monitors[18].denied);
        NSDictionary *snapshot=[NSJSONSerialization JSONObjectWithData:activityData options:0 error:nil];
        assert([snapshot[@"rows"] count]==160 && [snapshot[@"error"] length]);
        printf("34 build monitors, %ld builds, one permission denial.\n",(long)builds);
    }else if(step==20 || step==21){
        BOOL update=NO,scope=NO,history=NO;
        for(NSView *view in root.subviews){
            if(![view isKindOfClass:CloudButton.class])continue;
            CloudButton *button=(CloudButton *)view;
            if(button.style==6){
                assert(!update && NSMinY(button.frame)>NSHeight(root.bounds)-45);
                assert([button.title isEqual:(step==20?@"Update Now":@"Updating…")]);
                assert(button.enabled==(step==20) && button.tag==(step==20?19:0));
                update=YES;
            }
            if(button.tag==110 && NSMinY(button.frame)<80)scope=YES;
            if(button.tag==17 && NSMinY(button.frame)>NSHeight(root.bounds)-45)history=YES;
        }
        assert(update && scope && history);
    }else if(step==22){
        BOOL version=NO,dismiss=NO;
        for(NSView *view in root.subviews){
            if(![view isKindOfClass:NSButton.class])continue;
            NSButton *button=(NSButton *)view;
            if(button.tag==116)version=button.enabled && button.toolTip.length && NSMinY(button.frame)<45;
            if(button.tag==94)dismiss=button.enabled && NSMinY(button.frame)>60;
        }
        assert(version && dismiss);
    }else if(step==23){failing=-2;}
    else if(step==24){
        if(!panel.visible)cloudy_show();
        [panel displayIfNeeded];[CATransaction flush];
        assert(panel.visible && root.layer.contents);
    }else if(step==25){
        CloudPlot *plot=nil;
        for(NSView *v in root.subviews)if([v isKindOfClass:CloudPlot.class])plot=(CloudPlot *)v;
        assert(plot && plot.values.length>=168*sizeof(double));
        assert(plot.seriesView && plot.metric>=0 && plot.metric<6);
        for(NSView *v in root.subviews)if([v isKindOfClass:CloudButton.class] && v.tag>=120 && v.tag<126)
            assert(((CloudButton *)v).metricSelected==(v.tag==120+plot.metric));
        for(int j=0;j<12;j++){
            NSPoint p=[plot pointAt:j*15];
            NSEvent *e=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:[plot convertPoint:p toView:nil]
                modifierFlags:0 timestamp:0 windowNumber:panel.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
            [plot mouseMoved:e];[panel displayIfNeeded];
            assert(plot.hover==j*15);
        }
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
    }else if(step==26){
        dismissPanel();
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.15]];
    }else if(step==27){failing=-3;}
    else if(step==28){failing=-4;}
    else if(step>=40 && step<=44){
        NSInteger tag=step<43?130:89;
        CloudSegments *control=nil;
        for(NSView *v in root.subviews)
            if([v isKindOfClass:CloudSegments.class] && v.tag==tag)control=(CloudSegments *)v;
        assert(control && control.enabled);
        control.selectedSegment=step<43?step-40:step-43;
        assert([control sendAction:control.action to:control.target]);
    }
    else if(step>=30 && step<36){
        NSInteger tag=120+step-30;
        NSButton *tile=nil;
        for(NSView *v in root.subviews)if([v isKindOfClass:CloudButton.class] && v.tag==tag)tile=(NSButton *)v;
        assert(tile.enabled && tile.toolTip.length && tile.accessibilityLabel.length);
        assert([tile sendAction:tile.action to:tile.target]);
    }
}}
void cloudy_expect(int ok,const void *p,size_t n) { @autoreleasepool {
    if(!ok){fprintf(stderr,"Stress test failed: %s\n",string(p,n).UTF8String);abort();}
}}

// Check native coordinates, including the panel anchor and document scaling.
// The test deliberately reverses the highlight before it reaches its target.
void cloudy_check_tab(int code,int index,int first) { @autoreleasepool {
    static NSRect windowFrame,tabFrame;
    static int checks;
    // Allow the user to work in another app during the geometry test.
    if(!panel.visible){assert(first && !checks);cloudy_show();panel.delegate=nil;}
    [panel displayIfNeeded];[CATransaction flush];
    CloudSegments *control=nil;
    for(NSView *v in root.subviews)
        if([v isKindOfClass:CloudSegments.class] && v.tag==code)control=(CloudSegments *)v;
    assert(control && control.enabled && control.selectedSegment==index);
    assert(darkAppearance(root.effectiveAppearance)==[NSProcessInfo.processInfo.arguments containsObject:@"--dark"]);
    if(first){
        windowFrame=panel.frame;
        tabFrame=[panel convertRectToScreen:[control convertRect:control.bounds toView:nil]];
    }
    for(int i=0;i<3;i++){
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.008]];
        NSRect tab=[panel convertRectToScreen:[control convertRect:control.bounds toView:nil]];
        if(!NSEqualRects(windowFrame,panel.frame) || !NSEqualRects(tab,tabFrame)){
            fprintf(stderr,"Tab %d/%d moved: panel %s -> %s, control %s -> %s\n",code,index,
                NSStringFromRect(windowFrame).UTF8String,NSStringFromRect(panel.frame).UTF8String,
                NSStringFromRect(tabFrame).UTF8String,NSStringFromRect(tab).UTF8String);
            abort();
        }
        assert(control.window==panel && panel.visible && root.layer.contents);
        checks++;
    }
    if(!first && code==130 && index==0)printf("Tab %d, %.0f × %.0f, %d samples checked\n",code,NSWidth(windowFrame),NSHeight(windowFrame),checks);
}}
int cloudy_live(void){
    if([NSProcessInfo.processInfo.arguments containsObject:@"--tabs"])return 3;
    if([NSProcessInfo.processInfo.arguments containsObject:@"--worker-windows"])return 2;
    return [NSProcessInfo.processInfo.arguments containsObject:@"--windows"];
}
void cloudy_measure_window(int expectedWidth) { @autoreleasepool {
    cloudy_show();
    assert(panel.visible && panel.frame.size.width==expectedWidth);
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];
    assert(panel.visible && root.window==panel && root.layer.contents);
    printf("Window %.0f x %.0f: ",panel.frame.size.width,panel.frame.size.height);
    cloudy_fixture(6);
}}
