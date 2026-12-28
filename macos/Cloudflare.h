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

static NSDictionary *keyQuery(void) {
    return @{(__bridge id)kSecClass:(__bridge id)kSecClassGenericPassword,
             (__bridge id)kSecAttrService:keyService, (__bridge id)kSecAttrAccount:@"analytics"};
}

// Existing generic passwords live in the file-based login keychain. Its
// access-control prompts use the legacy interaction flag. Keep the silent
// interval scoped to one lookup and restore the previous setting on exit.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static NSData *readToken(BOOL interactive) {
    NSMutableDictionary *query=keyQuery().mutableCopy;
    query[(__bridge id)kSecReturnData]=@YES;
    query[(__bridge id)kSecMatchLimit]=(__bridge id)kSecMatchLimitOne;
    CFTypeRef result=NULL;
    @synchronized(host) {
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
static NSData *storedToken(void) { return readToken(NO); }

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
        OSStatus rc=SecItemUpdate((__bridge CFDictionaryRef)keyQuery(),(__bridge CFDictionaryRef)update);
        if (rc==errSecItemNotFound) {
            NSMutableDictionary *insert=keyQuery().mutableCopy;
            [insert addEntriesFromDictionary:update];
            insert[(__bridge id)kSecAttrAccessible]=(__bridge id)kSecAttrAccessibleWhenUnlockedThisDeviceOnly;
            rc=SecItemAdd((__bridge CFDictionaryRef)insert,NULL);
        }
        if (rc!=errSecSuccess) return 0;
    }
    [NSUserDefaults.standardUserDefaults setObject:[NSData dataWithBytes:p length:n] forKey:profileKey];
    candidate=nil; return 1;
}}
int cloudy_forget(void) { @autoreleasepool {
    if (mode==2) return 0;
    OSStatus rc=SecItemDelete((__bridge CFDictionaryRef)keyQuery());
    if (rc!=errSecSuccess && rc!=errSecItemNotFound) return 0;
    [NSUserDefaults.standardUserDefaults removeObjectForKey:profileKey];
    candidate=nil; return 1;
}}
void cloudy_cancel(void) { @autoreleasepool {
    generation++; [task cancel]; task=nil; reply=nil; candidate=nil; lookupToken=nil;
    account.enabled=YES; secret.enabled=YES;
    [events removeObject:@(-2)];
}}
int cloudy_status(void) { return (int)responseStatus; }
// Lookup and analytics share the same generation, cancellation and Keychain
// policy. A single interactive approval covers the pair of requests.
static void cloudRequest(NSData *body,NSString *accountID,int useField) {
    if(mode==2)return;
    [task cancel]; NSUInteger serial=++generation;
    BOOL lookup=accountID!=nil;
    NSData *input=useField==1 ? candidate : lookupToken;
    lookupToken=nil;reply=nil;
    account.enabled=NO;secret.enabled=NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        NSData *token=(input || useField==1)?input:readToken(useField==2);
        dispatch_async(dispatch_get_main_queue(), ^{
            if(serial!=generation)return;
            if(!token.length){
                account.enabled=YES;secret.enabled=YES;responseStatus=-1;enqueue(-2);return;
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
            task=[session dataTaskWithRequest:req completionHandler:^(NSData *result,NSURLResponse *response,NSError *error){
                NSInteger status=error?0:((NSHTTPURLResponse *)response).statusCode;
                NSData *payload=lookup?workersPlan(result,status,(NSInteger)NSDate.date.timeIntervalSince1970):
                    (result.length<=8388608?result:nil);
                dispatch_async(dispatch_get_main_queue(), ^{
                    if(serial!=generation)return;
                    task=nil;
                    if(lookup)lookupToken=token;
                    else {account.enabled=YES;secret.enabled=YES;}
                    responseStatus=status;reply=payload;enqueue(-2);
                });
            }];
            [task resume];
        });
    });
}
void cloudy_detect(const void *p,size_t n,int useField) { @autoreleasepool {
    NSString *identifier=string(p,n);
    NSCharacterSet *hex=[NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdefABCDEF"];
    if(identifier.length!=32 || [identifier rangeOfCharacterFromSet:hex.invertedSet].location!=NSNotFound){
        responseStatus=400;reply=nil;enqueue(-2);return;
    }
    cloudRequest(nil,identifier,useField);
}}
void cloudy_send(const void *data,size_t n,int useField) { @autoreleasepool {
    cloudRequest([NSData dataWithBytes:data length:n],nil,useField);
}}
