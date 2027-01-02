// Tokens stay in the secure field, request and Keychain. They are never
// serialized into the Blood state, defaults, command line or diagnostic output.
static NSData *candidate, *lookupToken;

static NSString *field(id x) {return [x isKindOfClass:NSString.class]?x:@"";}
static NSDictionary *object(id x) {return [x isKindOfClass:NSDictionary.class]?x:@{};}
static NSArray *array(id x) {return [x isKindOfClass:NSArray.class]?x:@[];}
static int parseDigits(const char *s,int n,int *out) {
    int v=0;
    for(int i=0;i<n;i++){
        if(s[i]<'0'||s[i]>'9')return 0;
        v=v*10+(s[i]-'0');
    }
    *out=v; return 1;
}
// Thread-safe RFC 3339 parser (avoids non-thread-safe NSISO8601DateFormatter across NSURLSession callbacks).
static NSInteger epoch(id raw){
    NSString *str=field(raw);
    if(str.length<20)return 0;
    const char *s=str.UTF8String;
    if(!s)return 0;
    int Y,M,D,h,m,sec;
    if(!parseDigits(s,4,&Y)||s[4]!='-'||!parseDigits(s+5,2,&M)||s[7]!='-'||!parseDigits(s+8,2,&D)||
       (s[10]!='T'&&s[10]!='t'&&s[10]!=' ')||!parseDigits(s+11,2,&h)||s[13]!=':'||!parseDigits(s+14,2,&m)||
       s[16]!=':'||!parseDigits(s+17,2,&sec))return 0;
    if(M<1||M>12||D<1||D>31||h>23||m>59||sec>60)return 0;
    int maxDay=(M==2)?((Y%4==0&&(Y%100!=0||Y%400==0))?29:28):(M==4||M==6||M==9||M==11)?30:31;
    if(D>maxDay)return 0;
    const char *p=s+19;
    if(*p=='.'){ p++; if(*p<'0'||*p>'9')return 0; while(*p>='0'&&*p<='9')p++; }
    int tz=0;
    if(*p=='Z'||*p=='z'){ p++; }
    else if(*p=='+'||*p=='-'){
        int sign=*p=='+'?1:-1, oh, om;
        if(!parseDigits(p+1,2,&oh)||p[3]!=':'||!parseDigits(p+4,2,&om)||oh>23||om>59)return 0;
        tz=sign*(oh*3600+om*60); p+=6;
    } else return 0;
    if(*p!='\0')return 0;
    int64_t y=Y-(M<=2), era=(y>=0?y:y-399)/400, yoe=y-era*400;
    int64_t doy=(153*(M+(M>2?-3:9))+2)/5+D-1;
    int64_t doe=yoe*365+yoe/4-yoe/100+doy;
    int64_t days=era*146097+doe-719468;
    return (NSInteger)(days*86400+h*3600+m*60+sec-tz);
}
#include "Subscriptions.h"
#include "Pages.h"

// The original connection keeps the "analytics" item. New credentials
// use the normalized Cloudflare account ID, never an editable display name.
static NSString *routeKey=@"analytics", *lookupKey;
static int routeSlot, responseSlot;
static NSMutableArray *responses;
static NSMutableDictionary<NSNumber *,NSURLSessionDataTask *> *requests;
void cloudy_route(const void *p,size_t n,int slot) { @autoreleasepool {
    routeKey=string(p,n);routeSlot=slot;
}}
int cloudy_response_slot(void) {return responseSlot;}

static NSDictionary *keyQuery(NSString *key) {
    return @{(__bridge id)kSecClass:(__bridge id)kSecClassGenericPassword,
             (__bridge id)kSecAttrService:keyService, (__bridge id)kSecAttrAccount:key};
}

// Existing generic passwords live in the file-based login keychain. Its
// access-control prompts use the legacy interaction flag. Keep the silent
// interval scoped to one lookup and restore the previous setting on exit.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static NSData *readTokenForRequest(NSString *key,BOOL interactive,NSUInteger serial) {
    NSMutableDictionary *query=keyQuery(key).mutableCopy;
    query[(__bridge id)kSecReturnData]=@YES;
    query[(__bridge id)kSecMatchLimit]=(__bridge id)kSecMatchLimitOne;
    CFTypeRef result=NULL;
    @synchronized(host) {
        // Another connection may have held the Keychain prompt while this
        // one waited. Recheck authorization after acquiring the lock.
        if(interactive && serial!=generation)return nil;
        Boolean prior=false;
        if(!interactive && (SecKeychainGetUserInteractionAllowed(&prior)!=errSecSuccess ||
                            SecKeychainSetUserInteractionAllowed(false)!=errSecSuccess)) return nil;
        @try {
            if(SecItemCopyMatching((__bridge CFDictionaryRef)query,&result)!=errSecSuccess) return nil;
            return CFBridgingRelease(result);
        } @finally {
            if(!interactive)SecKeychainSetUserInteractionAllowed(prior);
        }
    }
}
#pragma clang diagnostic pop
static NSData *readToken(NSString *key) {return readTokenForRequest(key,NO,0);}

int cloudy_validate(void) { @autoreleasepool {
    candidate=nil;
    NSString *token=[secret.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (!token.length) return 0;
    if (token.length>1024 || [token rangeOfCharacterFromSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].location!=NSNotFound ||
        [token rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound ||
        ![token canBeConvertedToEncoding:NSASCIIStringEncoding]) return -1;
    candidate=[token dataUsingEncoding:NSUTF8StringEncoding]; return 1;
}}

int cloudy_save(const void *p,size_t n,int useField) { @autoreleasepool {
    if (capturing) return 0;
    if (useField==1) {
        if (!candidate.length) return 0;
        NSDictionary *update=@{(__bridge id)kSecValueData:candidate};
        OSStatus rc=SecItemUpdate((__bridge CFDictionaryRef)keyQuery(routeKey),(__bridge CFDictionaryRef)update);
        if (rc==errSecItemNotFound) {
            NSMutableDictionary *insert=keyQuery(routeKey).mutableCopy;
            [insert addEntriesFromDictionary:update];
            insert[(__bridge id)kSecAttrAccessible]=(__bridge id)kSecAttrAccessibleWhenUnlockedThisDeviceOnly;
            rc=SecItemAdd((__bridge CFDictionaryRef)insert,NULL);
        }
        if (rc!=errSecSuccess) return 0;
    }
    [NSUserDefaults.standardUserDefaults setObject:[NSData dataWithBytes:p length:n] forKey:profileKey];
    candidate=nil; return 1;
}}
int cloudy_remove(const void *p,size_t n) { @autoreleasepool {
    if (capturing) return 0;
    OSStatus rc=SecItemDelete((__bridge CFDictionaryRef)keyQuery(routeKey));
    if (rc!=errSecSuccess && rc!=errSecItemNotFound) return 0;
    if(n)[NSUserDefaults.standardUserDefaults setObject:[NSData dataWithBytes:p length:n] forKey:profileKey];
    else [NSUserDefaults.standardUserDefaults removeObjectForKey:profileKey];
    candidate=nil; return 1;
}}
void cloudy_cancel(void) { @autoreleasepool {
    generation++;
    cancelMetrics();
    for(NSURLSessionDataTask *request in requests.allValues)[request cancel];
    [requests removeAllObjects];[responses removeAllObjects];
    reply=nil;candidate=nil;lookupToken=nil;lookupKey=nil;
    account.enabled=YES; secret.enabled=YES;accountName.enabled=YES;
    [events removeObject:@(-2)];
}}
int cloudy_status(void) { return (int)responseStatus; }
// Deliver the payload and its route together, even when several network
// callbacks run before the event pump gets to drain the first response.
static void deliver(int slot,NSInteger status,NSData *body,NSString *key,NSData *token) {
    if(!responses)responses=[NSMutableArray new];
    [responses addObject:@{@"slot":@(slot),@"status":@(status),@"body":body?:NSData.data,
                           @"key":key,@"lookup":token?:NSData.data}];
    enqueue(-2);
}
static void takeResponse(void) {
    NSDictionary *r=responses.firstObject;
    if(!r)return;
    [responses removeObjectAtIndex:0];
    responseSlot=[r[@"slot"] intValue];responseStatus=[r[@"status"] integerValue];reply=r[@"body"];
    lookupToken=[r[@"lookup"] length]?r[@"lookup"]:nil;lookupKey=r[@"key"];
    if(!lookupToken)account.enabled=secret.enabled=accountName.enabled=YES;
}
// A read and its follow-up requests share one cancellation generation and
// one credential. takeResponse hands the credential only to the matching route.
typedef NS_ENUM(int, CloudRead) { GraphRead, PlanRead, ProjectRead, PagesGraphRead };
static void cloudRequest(NSData *body,NSString *path,int useField,CloudRead kind,int number) {
    if(capturing)return;
    NSUInteger serial=generation;
    NSString *key=routeKey;
    int slot=routeSlot;
    if(!requests)requests=[NSMutableDictionary new];
    BOOL lookup=path!=nil;
    NSData *input=useField==1 ? candidate : ([lookupKey isEqual:key]?lookupToken:nil);
    lookupToken=nil;reply=nil;
    account.enabled=NO;secret.enabled=NO;accountName.enabled=NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        NSData *token=(input || useField==1)?input:readTokenForRequest(key,useField==2,serial);
        dispatch_async(dispatch_get_main_queue(), ^{
            if(serial!=generation)return;
            if(!token.length){
                if(!lookup)cancelMetrics();
                deliver(slot,-1,nil,key,nil);return;
            }
            NSString *url=lookup?[@"https://api.cloudflare.com/client/v4/accounts/" stringByAppendingString:path]:
                @"https://api.cloudflare.com/client/v4/graphql";
            NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:url]];
            if(lookup) {
                req.HTTPMethod=@"GET";req.timeoutInterval=kind==PlanRead?6:15;
            } else {
                req.HTTPMethod=@"POST";req.HTTPBody=body;
                [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
            }
            [req setValue:@"application/json" forHTTPHeaderField:@"Accept"];
            [req setValue:[@"Bearer " stringByAppendingString:string(token.bytes,token.length)] forHTTPHeaderField:@"Authorization"];
            if(kind==GraphRead && metricQueries)startMetrics([req valueForHTTPHeaderField:@"Authorization"]);
            NSURLSessionDataTask *task=[session dataTaskWithRequest:req completionHandler:^(NSData *result,NSURLResponse *response,NSError *error){
                NSInteger status=error?0:((NSHTTPURLResponse *)response).statusCode;
                NSData *payload=nil;
                if(kind==PlanRead)payload=workersPlan(result,status,(NSInteger)NSDate.date.timeIntervalSince1970);
                else if(kind==ProjectRead)payload=status==200?pageMetadata(result,number):nil;
                else if(result.length<=8388608)payload=result;
                dispatch_async(dispatch_get_main_queue(), ^{
                    if(serial!=generation)return;
                    [requests removeObjectForKey:@(slot)];
                    deliver(slot,status,payload,key,kind==GraphRead?nil:token);
                });
            }];
            requests[@(slot)]=task;[task resume];
        });
    });
}
void cloudy_detect(const void *p,size_t n,int useField) { @autoreleasepool {
    NSString *identifier=string(p,n);
    if(!isHex32(identifier)){
        deliver(routeSlot,400,nil,routeKey,nil);return;
    }
    cloudRequest(nil,[identifier stringByAppendingString:@"/subscriptions"],useField,PlanRead,0);
}}
void cloudy_send(const void *data,size_t n,int useField) { @autoreleasepool {
    cloudRequest([NSData dataWithBytes:data length:n],nil,useField,GraphRead,0);
}}
void cloudy_projects(const void *p,size_t n,const void *project,size_t len,int number,int useField) { @autoreleasepool {
    NSString *identifier=string(p,n), *name=string(project,len);
    if(!isHex32(identifier) || (len?!pageProjectName(name):number<1 || number>100)){
        deliver(routeSlot,400,nil,routeKey,nil);return;
    }
    NSString *path=len?[NSString stringWithFormat:@"%@/pages/projects/%@",identifier,name]:
        [NSString stringWithFormat:@"%@/pages/projects?page=%d&per_page=10",identifier,number];
    cloudRequest(nil,path,useField,ProjectRead,len?0:number);
}}
void cloudy_pages_query(const void *data,size_t n) { @autoreleasepool {
    cloudRequest([NSData dataWithBytes:data length:n],nil,0,PagesGraphRead,0);
}}
