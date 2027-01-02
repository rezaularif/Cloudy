// Pages responses may include environment variables, Git configuration and
// beacon tokens. Only this projection can enter the app's response queue.
static BOOL pageProjectName(NSString *name) {
    if(!name.length || name.length>255 || [name hasPrefix:@"-"])return NO;
    NSCharacterSet *allowed=[NSCharacterSet characterSetWithCharactersInString:@"abcdefghijklmnopqrstuvwxyz0123456789-"];
    return [name rangeOfCharacterFromSet:allowed.invertedSet].location==NSNotFound;
}

// Only a hostname supplied by the Pages catalog can be opened. Reject paths,
// credentials, ports and malformed labels before creating a browser URL.
static BOOL pageHost(NSString *hostName) {
    if(!hostName.length || hostName.length>253 || ![hostName containsString:@"."])return NO;
    NSCharacterSet *allowed=[NSCharacterSet characterSetWithCharactersInString:@"abcdefghijklmnopqrstuvwxyz0123456789-"];
    for(NSString *part in [hostName componentsSeparatedByString:@"."]){
        if(!part.length || part.length>63 || [part hasPrefix:@"-"] || [part hasSuffix:@"-"] ||
           [part rangeOfCharacterFromSet:allowed.invertedSet].location!=NSNotFound)return NO;
    }
    return YES;
}
void cloudy_site(const void *p,size_t n) { @autoreleasepool {
    NSString *hostName=string(p,n);
    if(!capturing && pageHost(hostName))
        [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:[@"https://" stringByAppendingString:hostName]]];
}}

static NSDictionary *pageDeployment(id raw) {
    NSDictionary *deployment=object(raw), *stage=object(deployment[@"latest_stage"]);
    NSDictionary *meta=object(object(deployment[@"deployment_trigger"])[@"metadata"]);
    NSInteger at=epoch(stage[@"ended_on"])?:epoch(stage[@"started_on"])?:epoch(deployment[@"created_on"]);
    return @{@"environment":field(deployment[@"environment"]),@"branch":field(meta[@"branch"]),
             @"stage":field(stage[@"name"]),@"status":field(stage[@"status"]),@"at":@(at)};
}

static NSDictionary *pageProject(id raw) {
    NSDictionary *project=object(raw);
    NSString *name=field(project[@"name"]);
    if(!pageProjectName(name))return nil;
    NSDictionary *production=object(project[@"canonical_deployment"]);
    id functions=production[@"uses_functions"];
    if(![functions isKindOfClass:NSNumber.class])functions=project[@"uses_functions"];
    int uses=[functions isKindOfClass:NSNumber.class]?[functions boolValue]:-1;
    NSString *subdomain=field(project[@"subdomain"]).lowercaseString;
    NSMutableOrderedSet *hosts=[NSMutableOrderedSet new];
    if(pageHost(subdomain))[hosts addObject:subdomain];
    for(id rawHost in array(project[@"domains"])){
        NSString *domain=field(rawHost).lowercaseString;
        if(pageHost(domain))[hosts addObject:domain];
    }
    return @{@"name":name,@"hosts":hosts.array,@"functions":@(uses),
             @"script":uses==0?@"":field(project[@"production_script_name"]),
             @"branch":field(project[@"production_branch"]),
             @"production":pageDeployment(production),@"latest":pageDeployment(project[@"latest_deployment"])};
}

static NSData *pageMetadata(NSData *data,int number) {
    if(!data.length || data.length>8388608)return nil;
    NSDictionary *envelope=object([NSJSONSerialization JSONObjectWithData:data options:0 error:nil]);
    if(![envelope[@"success"] isEqual:@YES] || array(envelope[@"errors"]).count)return nil;
    id result=envelope[@"result"];
    BOOL single=number==0;
    if(!single && ![result isKindOfClass:NSArray.class])return nil;
    NSArray *rows=single?@[result?:NSNull.null]:result;
    if(rows.count>10)return nil;
    NSMutableArray *projects=[NSMutableArray new];
    for(id row in rows){
        NSDictionary *project=pageProject(row);
        if(!project)return nil;
        [projects addObject:project];
    }
    BOOL more=NO;
    if(!single){
        NSDictionary *info=object(envelope[@"result_info"]);
        for(NSString *key in @[@"page",@"total_pages",@"total_count"]){
            if(info[key] && ![info[key] isKindOfClass:NSNumber.class])return nil;
        }
        if(info[@"page"] && [info[@"page"] integerValue]!=number)return nil;
        if(info[@"total_pages"])more=[info[@"total_pages"] integerValue]>number;
        else if(info[@"total_count"])more=[info[@"total_count"] integerValue]>(number-1)*10+(NSInteger)rows.count;
        else more=rows.count==10;
        if(more && !rows.count)return nil;
    }
    return [NSJSONSerialization dataWithJSONObject:@{@"projects":projects,@"more":@(more)} options:0 error:nil];
}
