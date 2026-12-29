// A Worker read shares one authorized credential with GraphQL. The two SQL
// queries are optional and run concurrently. Publish them as one snapshot.
static NSString *metricsAccount;
static NSArray<NSData *> *metricQueries;
static NSURLSessionDataTask *metricTasks[2];
static NSData *metricResults[2];
static NSUInteger metricGeneration;

static void cancelMetrics(void){
    metricGeneration++;
    [events removeObject:@(-7)];
    for(int i=0;i<2;i++){
        [metricTasks[i] cancel];metricTasks[i]=nil;metricResults[i]=nil;
    }
    metricsAccount=nil;metricQueries=nil;
}
void cloudy_worker_queries(const void *p,size_t n,const void *first,size_t a,const void *second,size_t b) { @autoreleasepool {
    cancelMetrics();
    NSString *identifier=string(p,n);
    if(capturing)return;
    if(!isHex32(identifier) || !a || !b){
        enqueue(-7);return;
    }
    metricsAccount=identifier;
    metricQueries=@[[NSData dataWithBytes:first length:a],[NSData dataWithBytes:second length:b]];
}}
static void startMetrics(NSString *authorization){
    if(!metricQueries)return;
    NSUInteger serial=metricGeneration;
    NSString *url=[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%@/analytics/sql",metricsAccount];
    for(int i=0;i<2;i++){
        NSMutableURLRequest *q=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:url]];
        q.HTTPMethod=@"POST";q.timeoutInterval=10;q.HTTPBody=metricQueries[i];
        [q setValue:authorization forHTTPHeaderField:@"Authorization"];
        [q setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
        [q setValue:@"application/json" forHTTPHeaderField:@"Accept"];
        metricTasks[i]=[session dataTaskWithRequest:q completionHandler:^(NSData *body,NSURLResponse *response,NSError *error){
            BOOL ok=!error && ((NSHTTPURLResponse *)response).statusCode==200 && body.length && body.length<=8388608;
            dispatch_async(dispatch_get_main_queue(),^{
                if(serial!=metricGeneration)return;
                metricTasks[i]=nil;
                metricResults[i]=ok?body:[@"{}" dataUsingEncoding:NSUTF8StringEncoding];
                if(metricResults[0] && metricResults[1])enqueue(-7);
            });
        }];
        [metricTasks[i] resume];
    }
    metricQueries=nil;metricsAccount=nil;
}
