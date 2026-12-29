// Tokens stay in the secure field, request and Keychain. They are never
// serialized into the Blood state, defaults, command line or diagnostic output.
static NSData *candidate, *lookupToken;

static NSString *field(id x) {return [x isKindOfClass:NSString.class]?x:@"";}
static NSDictionary *object(id x) {return [x isKindOfClass:NSDictionary.class]?x:@{};}
static NSArray *array(id x) {return [x isKindOfClass:NSArray.class]?x:@[];}
static NSInteger epoch(id raw){
    if(!field(raw).length)return 0;
    static NSISO8601DateFormatter *dates,*fractional;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        dates=[NSISO8601DateFormatter new];fractional=[NSISO8601DateFormatter new];
        fractional.formatOptions=NSISO8601DateFormatWithInternetDateTime|NSISO8601DateFormatWithFractionalSeconds;
    });
    return (NSInteger)([fractional dateFromString:raw]?:[dates dateFromString:raw]).timeIntervalSince1970;
}
#include "Subscriptions.h"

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
#ifdef CLOUDY_TEST
static NSData *storedToken(void) { return readToken(@"analytics"); }
#endif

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
    if (mode==2) return 0;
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
    if (mode==2) return 0;
    OSStatus rc=SecItemDelete((__bridge CFDictionaryRef)keyQuery(routeKey));
    if (rc!=errSecSuccess && rc!=errSecItemNotFound) return 0;
    if(n)[NSUserDefaults.standardUserDefaults setObject:[NSData dataWithBytes:p length:n] forKey:profileKey];
    else [NSUserDefaults.standardUserDefaults removeObjectForKey:profileKey];
    candidate=nil; return 1;
}}
void cloudy_cancel(void) { @autoreleasepool {
    generation++;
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
// Lookup and analytics share the same generation, cancellation and Keychain
// policy. A single interactive approval covers the pair of requests.
static void cloudRequest(NSData *body,NSString *accountID,int useField) {
    if(mode==2)return;
    NSUInteger serial=generation;
    NSString *key=routeKey;
    int slot=routeSlot;
    if(!requests)requests=[NSMutableDictionary new];
    BOOL lookup=accountID!=nil;
    NSData *input=useField==1 ? candidate : ([lookupKey isEqual:key]?lookupToken:nil);
    lookupToken=nil;reply=nil;
    account.enabled=NO;secret.enabled=NO;accountName.enabled=NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        NSData *token=(input || useField==1)?input:readTokenForRequest(key,useField==2,serial);
        dispatch_async(dispatch_get_main_queue(), ^{
            if(serial!=generation)return;
            if(!token.length){
                deliver(slot,-1,nil,key,nil);return;
            }
            NSString *url=lookup?[NSString stringWithFormat:@"https://api.cloudflare.com/client/v4/accounts/%@/subscriptions",accountID]:
                @"https://api.cloudflare.com/client/v4/graphql";
            NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:url]];
            if(lookup) {
                req.HTTPMethod=@"GET";req.timeoutInterval=6;
            } else {
                req.HTTPMethod=@"POST";req.HTTPBody=body;
                [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
            }
            [req setValue:@"application/json" forHTTPHeaderField:@"Accept"];
            [req setValue:[@"Bearer " stringByAppendingString:string(token.bytes,token.length)] forHTTPHeaderField:@"Authorization"];
            NSURLSessionDataTask *task=[session dataTaskWithRequest:req completionHandler:^(NSData *result,NSURLResponse *response,NSError *error){
                NSInteger status=error?0:((NSHTTPURLResponse *)response).statusCode;
                NSData *payload=lookup?workersPlan(result,status,(NSInteger)NSDate.date.timeIntervalSince1970):
                    (result.length<=8388608?result:nil);
                dispatch_async(dispatch_get_main_queue(), ^{
                    if(serial!=generation)return;
                    [requests removeObjectForKey:@(slot)];
                    deliver(slot,status,payload,key,lookup?token:nil);
                });
            }];
            requests[@(slot)]=task;[task resume];
        });
    });
}
void cloudy_detect(const void *p,size_t n,int useField) { @autoreleasepool {
    NSString *identifier=string(p,n);
    NSCharacterSet *hex=[NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdefABCDEF"];
    if(identifier.length!=32 || [identifier rangeOfCharacterFromSet:hex.invertedSet].location!=NSNotFound){
        deliver(routeSlot,400,nil,routeKey,nil);return;
    }
    cloudRequest(nil,identifier,useField);
}}
void cloudy_send(const void *data,size_t n,int useField) { @autoreleasepool {
    cloudRequest([NSData dataWithBytes:data length:n],nil,useField);
}}
