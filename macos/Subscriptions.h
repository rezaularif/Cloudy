// Cloudflare returns subscriptions for every product on this account. Project
// only the Workers tier and current cycle into Blood. Never log or save the body.
static NSData *planResult(NSInteger kind, NSInteger start, NSInteger end) {
    return [NSJSONSerialization dataWithJSONObject:@{@"kind":@(kind),@"start":@(start),@"end":@(end)}
        options:0 error:nil];
}
static NSData *workersPlan(NSData *data,NSInteger status,NSInteger now) {
    // 0 = inaccessible, 1 = free, 2 = paid Standard, 3 = other or unverifiable.
    if(status==401 || status==403) return planResult(0,0,0);
    if(status!=200 || !data.length || data.length>2097152) return planResult(3,0,0);
    NSDictionary *envelope=object([NSJSONSerialization JSONObjectWithData:data options:0 error:nil]);
    NSArray *subscriptions=array(envelope[@"result"]);
    NSDictionary *info=object(envelope[@"result_info"]);
    if(![envelope[@"success"] isEqual:@YES] || ![envelope[@"result"] isKindOfClass:NSArray.class] ||
        array(envelope[@"errors"]).count) return planResult(3,0,0);
    for(NSString *key in @[@"total_pages",@"page",@"total_count",@"count"]){
        id value=info[key];
        if(value && (![value isKindOfClass:NSNumber.class] ||
            [value integerValue]>([key containsString:@"count"]?(NSInteger)subscriptions.count:1)))return planResult(3,0,0);
    }
    NSInteger start=0,end=0;
    for(id row in subscriptions){
        NSDictionary *sub=object(row), *rate=object(sub[@"rate_plan"]);
        NSString *key=field(rate[@"id"]).lowercaseString;
        NSString *name=field(rate[@"public_name"]).lowercaseString;
        NSString *state=field(sub[@"state"]).lowercaseString;
        if([state isEqual:@"expired"] || [state isEqual:@"failed"])continue;
        if([field(rate[@"scope"]).lowercaseString isEqual:@"zone"])continue;
        if(!key.length && !name.length)return planResult(3,0,0);
        if(![key containsString:@"worker"] && ![name containsString:@"worker"])continue;
        if([key isEqual:@"workers_free"] || [name isEqual:@"workers free"])continue;
        NSInteger from=epoch(sub[@"current_period_start"]),to=epoch(sub[@"current_period_end"]);
        if(([state isEqual:@"cancelled"] || [state isEqual:@"canceled"]) && to>0 && to<=now)continue;
        BOOL standard=[@[@"workers_paid",@"workers_standard",@"workers_paid_standard"] containsObject:key] ||
            [@[@"workers paid",@"workers standard",@"workers paid plan",@"workers paid (standard)"] containsObject:name];
        if(!standard || [rate[@"is_contract"] isEqual:@YES] || start ||
           ![@[@"paid",@"provisioned"] containsObject:state] || from<=0 || from>now || to<=now ||
           to-from>32*86400) return planResult(3,0,0);
        start=from;end=to;
    }
    // Workers Free is the default when a successful, complete account list
    // has no Workers subscription. Errors and partial lists never imply Free.
    return planResult(start?2:1,start,end);
}
