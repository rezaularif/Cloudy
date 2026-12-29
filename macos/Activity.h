// Read-only, opt-in Workers Builds watcher. Keep API payloads (which may
// include repository metadata) off the UI queue. Retain only display fields.
typedef NS_ENUM(NSInteger, Phase) { Queued=1, Building, Deployed, Failed, Passed, Cancelled, Rollout, Skipped };
static const NSInteger successSeconds=5;
static NSString *phaseName(NSInteger p) {
    return @[@"",@"Queued",@"Building",@"Deployed",@"Build failed",@"Build passed",@"Canceled",@"Rolling out",@"Skipped"][p];
}
static NSDictionary *activityEntry(NSString *name,Phase phase,NSInteger when,NSString *detail) {
    if(!when||!name.length)return nil;
    return @{@"name":name,@"state":@(phase),@"at":@(when),@"detail":detail?:@""};
}
static NSDictionary *buildEntry(NSString *name,NSDictionary *build) {
    NSString *status=field(build[@"status"]),*outcome=field(build[@"build_outcome"]);
    Phase phase;
    NSInteger when=epoch(build[@"created_on"]);
    if([status isEqual:@"queued"])phase=Queued;
    else if([status isEqual:@"running"] || [status isEqual:@"initializing"]){
        phase=Building;
        // Both API states share one Building label. Keep the same start
        // time when execution begins, excluding time spent in the queue.
        when=epoch(build[@"initializing_on"])?:epoch(build[@"running_on"])?:when;
    } else if([status isEqual:@"stopped"]){
        if([outcome isEqual:@"success"])phase=Passed;
        else if([outcome isEqual:@"fail"]||[outcome isEqual:@"failed"])phase=Failed;
        else if([outcome isEqual:@"skipped"])phase=Skipped;
        else if([outcome isEqual:@"cancelled"]||[outcome isEqual:@"terminated"])phase=Cancelled;
        else return nil;
        when=epoch(build[@"stopped_on"])?:epoch(build[@"modified_on"])?:when;
    }else return nil;
    NSString *branch=field(object(build[@"build_trigger_metadata"])[@"branch"]);
    return activityEntry(name,phase,when,branch.length<=100?branch:@"");
}
static NSDictionary *deploymentEntry(NSString *name,NSDictionary *deploy) {
    NSArray *versions=array(deploy[@"versions"]);
    if(!versions.count) return nil;
    NSMutableArray *weights=[NSMutableArray new];
    for(id version in versions){
        id weight=object(version)[@"percentage"];
        if(![weight isKindOfClass:NSNumber.class]||[weight doubleValue]<0||[weight doubleValue]>100)return nil;
        [weights addObject:[NSString stringWithFormat:@"%g%%",[weight doubleValue]]];
    }
    return activityEntry(name,versions.count>1?Rollout:Deployed,epoch(deploy[@"created_on"]),
                         [[weights componentsJoinedByString:@" / "] stringByAppendingString:@" of traffic"]);
}
static NSArray *sortedEntries(NSArray *rows) {
    return [rows sortedArrayUsingComparator:^NSComparisonResult(NSDictionary *a,NSDictionary *b) {
        NSComparisonResult byTime=[b[@"at"] compare:a[@"at"]];
        if(byTime==NSOrderedSame){
            // The API can report two changes in the same second. Prioritize
            // work in progress and failures over a prior successful release.
            const int rank[]={9,0,1,3,2,4,5,3,6};
            return [@(rank[[a[@"state"] intValue]]) compare:@(rank[[b[@"state"] intValue]])];
        }
        return byTime;
    }];
}
static NSDictionary *statusEntry(NSArray *rows,NSInteger now){
    // Active work wins. For completed work, only the latest outcome
    // may show a badge. Don't resurrect an older failure when it expires.
    for(NSDictionary *row in rows){
        NSInteger p=[row[@"state"] integerValue];
        if(p==Queued||p==Building)return row;
    }
    NSDictionary *row=rows.firstObject;
    NSInteger p=[row[@"state"] integerValue],time=[row[@"at"] integerValue];
    return now-time<(p==Failed?1800:600)?row:nil;
}
@interface BuildMonitor : NSObject
@property(copy) NSString *account,*key,*label;
@property NSInteger completed;
- (void)startNow;
- (void)start;
- (void)publish;
@property(strong) NSURLSessionDataTask *request;
@property(strong) NSTimer *poll,*expire;
@property(strong) NSMutableDictionary *builds,*deploys,*checked;
@property(strong) NSDictionary *names,*lastSuccess;
@property(strong) NSMutableArray *jobs;
@property(strong) NSMutableOrderedSet *due;
@property BOOL automatic,running,denied,needsToken;
@property NSInteger catalogAt,lastCheck,lastFull,watchStarted;
@property(copy) NSString *problem;
@end
// The first monitor owns the shared menu badge and its expiry timer.
static BuildMonitor *monitor;
static NSArray<BuildMonitor *> *monitors;
static NSMutableArray<BuildMonitor *> *waiting;
static NSInteger runningMonitors;
static NSString *historyScope;
static NSTimer *publishTimer;
static void pumpMonitors(void);
static BOOL isCurrent(BuildMonitor *m){return m==monitor || [monitors containsObject:m];}
static void stopMonitoring(void){
    for(BuildMonitor *m in monitors){[m.poll invalidate];[m.request cancel];}
    [publishTimer invalidate];publishTimer=nil;waiting=nil;monitors=nil;runningMonitors=0;historyScope=nil;
    [monitor.expire invalidate];[monitor.poll invalidate];[monitor.request cancel];monitor=nil;activityData=nil;menuState(0,nil);
    [events removeObject:@(-4)];
}
@implementation BuildMonitor
- (instancetype)init {
    if((self=[super init])){
        _watchStarted=(NSInteger)NSDate.date.timeIntervalSince1970;
        _builds=[NSMutableDictionary new];_deploys=[NSMutableDictionary new];_checked=[NSMutableDictionary new];
        _due=[NSMutableOrderedSet new];_jobs=[NSMutableArray new];
    }
    return self;
}
- (void)showStatus:(NSDictionary *)current now:(NSInteger)now {
    int state=[current[@"state"] intValue];
    NSInteger at=[current[@"at"] integerValue];
    BOOL success=state==Passed || state==Deployed;
    if(success){
        // The poll can arrive well after completion. Give each new result a
        // full five seconds on screen, without replaying it on refresh.
        if([current isEqual:_lastSuccess]){
            if(iconState==state && _expire.valid)return;
            state=0;
        }else if(at<=_watchStarted-successSeconds)state=0;
        else self.lastSuccess=current;
    }
    [_expire invalidate];_expire=nil;
    if(state && (success || !_automatic)){
        // Manual mode also expires unconfirmed active work and other outcomes.
        NSInteger ttl=success?successSeconds:state<=Building?120:at+(state==Failed?1800:600)-now;
        _expire=[NSTimer timerWithTimeInterval:MAX(1,ttl) repeats:NO block:^(NSTimer *t){
            if(t!=monitor.expire)return;
            monitor.expire=nil;
            menuState(0,nil);
        }];
        [NSRunLoop.mainRunLoop addTimer:_expire forMode:NSRunLoopCommonModes];
    }
    NSString *name=current[@"name"];
    if(current[@"account"])name=[NSString stringWithFormat:@"%@ · %@",current[@"account"],name];
    menuState(state,state?[NSString stringWithFormat:@"%@ · %@",name,phaseName(state)]:nil);
}
- (NSArray *)rows {
    NSMutableArray *rows=[NSMutableArray new];
    for(NSString *name in _builds) {
        NSDictionary *build=_builds[name],*deployed=_deploys[name];
        if([build[@"state"] integerValue]==Passed && deployed &&
           [deployed[@"at"] integerValue]>=[build[@"started"] integerValue]) continue;
        [rows addObject:build];
    }
    [rows addObjectsFromArray:_deploys.allValues];
    return rows;
}
- (void)publish {
    NSInteger now=(NSInteger)NSDate.date.timeIntervalSince1970;
    NSMutableArray *rows=[NSMutableArray new];
    BOOL denied=NO,empty=YES;
    NSInteger checked=0,errors=0;
    NSString *problem=@"";
    NSArray *members=monitors?:@[self];
    BOOL showNames=members.count>1;
    for(BuildMonitor *m in members){
        BOOL visible=!historyScope.length || [m.account isEqual:historyScope];
        if(m.problem.length){
            if(visible){denied|=m.denied;problem=m.problem;errors++;}
            continue;
        }
        if(visible){
            if(!m.names || m.names.count)empty=NO;
            if(m.names.count)checked=MAX(checked,m.completed);
        }
        for(NSDictionary *entry in m.rows){
            if(!showNames){[rows addObject:entry];continue;}
            NSMutableDictionary *row=entry.mutableCopy;row[@"account"]=m.label;row[@"account_id"]=m.account;
            [rows addObject:row];
        }
    }
    NSArray *sorted=sortedEntries(rows);
    // The menu badge follows every monitored account, regardless of the
    // dashboard filter. Apply the scope before capping the history rows.
    [monitor showStatus:statusEntry(sorted,now) now:now];
    if(showNames && historyScope.length){
        NSMutableArray *filtered=[NSMutableArray new];
        for(NSDictionary *row in sorted)if([row[@"account_id"] isEqual:historyScope])[filtered addObject:row];
        sorted=filtered;
    }
    if(sorted.count>160)sorted=[sorted subarrayWithRange:NSMakeRange(0,160)];
    if(showNames && !historyScope.length && errors){
        problem=[NSString stringWithFormat:@"Build checks failed for %ld of %lu accounts.",(long)errors,(unsigned long)members.count];
        denied=NO;
    }
    activityData=[NSJSONSerialization dataWithJSONObject:@{
        @"rows":sorted,@"error":problem,@"checked":@(checked),
        @"empty_catalog":(empty && !errors ? @YES : @NO),@"access_denied":@(denied)
    } options:0 error:nil];
    if(![events containsObject:@(-4)])enqueue(-4);
}
- (void)finish {
    self.request=nil;_running=NO;[_jobs removeAllObjects];
    _completed=_lastCheck;
    if(monitors.count){
        runningMonitors--;
        pumpMonitors();
    }
    if(monitors.count<2)[self publish];
    else if(!publishTimer)publishTimer=[NSTimer scheduledTimerWithTimeInterval:.15 repeats:NO block:^(NSTimer *t){
        if(t!=publishTimer)return;
        publishTimer=nil;[monitor publish];
    }];
    if(!_automatic || _denied || _needsToken)return;
    BOOL active=NO;
    for(NSDictionary *row in _builds.allValues)if([row[@"state"] intValue]<=Building){active=YES;break;}
    NSTimeInterval seconds=(_problem.length || !_names.count)?300:active?15:60;
    __weak BuildMonitor *weakSelf=self;
    _poll=[NSTimer scheduledTimerWithTimeInterval:seconds repeats:NO block:^(NSTimer *t){(void)t;[weakSelf start];}];
    _poll.tolerance=seconds*.1;
}
- (void)consume:(id)result job:(NSDictionary *)job {
    NSString *kind=job[@"kind"];
    if([kind isEqual:@"catalog"]){
        if(![result isKindOfClass:NSArray.class]){self.problem=@"Couldn’t read the Worker list.";return;}
        NSMutableDictionary *catalog=[NSMutableDictionary new];
        for(id value in result){
            NSDictionary *script=object(value);NSString *name=field(script[@"id"]),*tag=field(script[@"tag"]);
            if(!name.length || !tag.length || tag.length>80 || name.length>255)continue;
            if([tag rangeOfCharacterFromSet:NSCharacterSet.alphanumericCharacterSet.invertedSet].location!=NSNotFound)continue;
            if([name rangeOfString:@"/"].location!=NSNotFound || [name isEqual:@".."] || [name isEqual:@"."])continue;
            catalog[tag]=name;
            NSInteger modified=epoch(script[@"modified_on"]);
            if(modified>[_checked[name] integerValue] && modified>_lastCheck-86400)[_due addObject:name];
            _checked[name]=@(modified);
            if(catalog.count>=1000)break;
        }
        if(!catalog.count && [result count]){self.problem=@"No Worker tags. Check Developer Platform → Workers → Metadata Read.";return;}
        NSSet *names=[NSSet setWithArray:catalog.allValues];
        for(NSMutableDictionary *dict in @[_builds,_deploys,_checked])
            for(NSString *key in dict.allKeys)if(![names containsObject:key])[dict removeObjectForKey:key];
        [_due intersectSet:names];_names=catalog;_catalogAt=_lastCheck;
        _lastFull=0;
        [self queueBuilds];
    } else if([kind isEqual:@"builds"]){
        if(![object(result)[@"builds"] isKindOfClass:NSDictionary.class]){
            self.problem=@"No build data returned. Try refreshing later.";return;
        }
        NSDictionary *entries=object(result)[@"builds"];
        for(NSString *tag in job[@"tags"]){
            NSString *name=_names[tag];
            if(!name)continue;
            NSDictionary *build=object(entries[tag]);
            NSDictionary *row=buildEntry(name,build);
            if(!row){[_builds removeObjectForKey:name];continue;}
            if([row[@"state"] integerValue]==Passed && [row[@"at"] integerValue]>=_lastCheck-86400 &&
               ![_builds[name][@"at"] isEqual:row[@"at"]]){
                [_due removeObject:name];[_due insertObject:name atIndex:0];
            }
            NSMutableDictionary *info=row.mutableCopy;
            info[@"started"]=@(epoch(build[@"created_on"])?:[row[@"at"] integerValue]);
            _builds[name]=info;
        }
    } else {
        NSString *name=job[@"name"];
        NSArray *deployments=array(object(result)[@"deployments"]);
        NSDictionary *d=deploymentEntry(name,object(deployments.firstObject));
        if(d)_deploys[name]=d;
    }
}
- (void)queueBuilds {
    NSArray *tags=_names.allKeys;
    // Between full scans only recheck known active jobs. Cap each fast
    // pass at three batches even when many Workers rebuild together.
    if(_lastFull && _lastCheck-_lastFull<60){
        NSMutableArray *active=[NSMutableArray new];
        for(NSString *tag in tags){
            NSInteger state=[_builds[_names[tag]][@"state"] integerValue];
            if(state==Queued || state==Building)[active addObject:tag];
            if(active.count==60)break;
        }
        if(active.count)tags=active;
        else _lastFull=_lastCheck;
    }else _lastFull=_lastCheck;
    for(NSUInteger i=0;i<tags.count;i+=20){
        NSArray *batch=[tags subarrayWithRange:NSMakeRange(i,MIN(20,tags.count-i))];
        [_jobs addObject:@{@"kind":@"builds",@"tags":batch,@"path":[@"/builds/builds/latest?external_script_ids=" stringByAppendingString:[batch componentsJoinedByString:@","]]}];
    }
}
- (void)next:(NSData *)token remaining:(NSInteger)remaining {
    if(!isCurrent(self))return;
    if(_problem.length){[self finish];return;}
    if(!_jobs.count && _due.count && remaining>0){
        NSString *name=_due.firstObject;[_due removeObjectAtIndex:0];
        static NSCharacterSet *scriptChars;
        if(!scriptChars){
            NSMutableCharacterSet *set=[NSCharacterSet.alphanumericCharacterSet mutableCopy];
            [set addCharactersInString:@"-_"];
            scriptChars=[set copy];
        }
        NSString *escaped=[name stringByAddingPercentEncodingWithAllowedCharacters:scriptChars];
        [_jobs addObject:@{@"kind":@"deployment",@"name":name,@"path":[NSString stringWithFormat:@"/workers/scripts/%@/deployments?per_page=1",escaped]}];
        remaining--;
    }
    if(!_jobs.count){[self finish];return;}
    NSDictionary *job=_jobs.firstObject;[_jobs removeObjectAtIndex:0];
    NSString *path=[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%@%@",_account,job[@"path"]];
    NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:path]];
    [req setValue:[@"Bearer " stringByAppendingString:string(token.bytes,token.length)] forHTTPHeaderField:@"Authorization"];
    [req setValue:@"application/json" forHTTPHeaderField:@"Accept"];
    self.request=[session dataTaskWithRequest:req completionHandler:^(NSData *bytes,NSURLResponse *response,NSError *error){
        NSInteger code=error?0:((NSHTTPURLResponse *)response).statusCode;
        NSDictionary *data=code==200 && bytes.length && bytes.length<=8388608?object([NSJSONSerialization JSONObjectWithData:bytes options:0 error:nil]):nil;
        dispatch_async(dispatch_get_main_queue(),^{
            if(!isCurrent(self))return;
            if(code==401){
                self.needsToken=YES;
                self.problem=@"Cloudflare rejected the token. Check it in Settings.";
            } else if(code==403){
                self.denied=YES;
                self.problem=@"Enable Developer Platform → Workers → Metadata Read, then refresh.";
            } else if(code==429)self.problem=@"Build checks paused. Cloudflare rate limit reached.";
            else if(code==404 && [job[@"kind"] isEqual:@"deployment"]){ /* not deployed yet */ }
            else if(![data[@"success"] isEqual:@YES] || !data[@"result"])self.problem=@"Build status unavailable. Try refreshing later.";
            else [self consume:data[@"result"] job:job];
            [self next:token remaining:remaining];
        });
    }];
    [_request resume];
}
- (void)start {
    if(_running || !isCurrent(self) || [waiting containsObject:self])return;
    [waiting addObject:self];pumpMonitors();
}
- (void)startNow {
    [_poll invalidate];_poll=nil;_running=YES;_denied=NO;_needsToken=NO;_problem=nil;
    _lastCheck=(NSInteger)NSDate.date.timeIntervalSince1970;
    if(!_names.count || _lastCheck-_catalogAt>=300)[_jobs addObject:@{@"path":@"/workers/scripts",@"kind":@"catalog"}];
    else [self queueBuilds];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        NSData *token=readToken(self.key);
        dispatch_async(dispatch_get_main_queue(),^{
            if(!isCurrent(self))return;
            if(!token.length){self.needsToken=YES;self.problem=@"Refresh to allow Keychain access.";[self finish];return;}
            [self next:token remaining:5];
        });
    });
}
@end
static void pumpMonitors(void){
    // Bound both Keychain work and HTTP jobs across accounts.
    while(waiting.count && runningMonitors<4){
        BuildMonitor *next=waiting.firstObject;
        [waiting removeObjectAtIndex:0];
        runningMonitors++;
        [next startNow];
    }
}
void cloudy_scope(const void *p,size_t n) { @autoreleasepool {
    historyScope=string(p,n);
    if(monitors.count>1)[monitor publish];
}}
void cloudy_watch(const void *p,size_t n,int enabled,int automatic) { @autoreleasepool {
    stopMonitoring();
    if(!enabled || capturing || !n)return;
    NSArray *connections=array([NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:p length:n] options:0 error:nil]);
    NSMutableArray *active=[NSMutableArray new];
    for(id entry in connections){
        NSDictionary *c=object(entry);
        NSString *accountID=field(c[@"id"]);
        if(!isHex32(accountID))continue;
        BuildMonitor *m=[BuildMonitor new];m.account=accountID;m.label=field(c[@"name"]);
        m.key=[c[@"legacy"] isEqual:@YES]?@"analytics":accountID;m.automatic=automatic;
        [active addObject:m];
    }
    monitors=active;monitor=active.firstObject;waiting=[NSMutableArray new];
    for(BuildMonitor *m in monitors)[m start];
}}
void cloudy_poll(void) { @autoreleasepool {
    for(BuildMonitor *m in monitors)if(!m.running){m.catalogAt=0;[m start];}
}}
