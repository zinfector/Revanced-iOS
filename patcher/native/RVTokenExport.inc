// SPDX-License-Identifier: MIT
// Explicit, one-shot capture from the app's normal outgoing Browse request.
@interface RVTokenRun : NSObject
@property(nonatomic,copy) NSString *run;
@property(nonatomic,copy) NSString *owner;
@property(nonatomic,copy) NSString *token;
@property(nonatomic,weak) id identity;
@property(nonatomic,weak) id provider;
@property(nonatomic) NSTimeInterval deadline;
@end
@implementation RVTokenRun @end
static RVTokenRun *RVTokenCurrent;
static BOOL RVTokenInstalled;

static void RVTokenClear(void) {
    RVTokenCurrent.token=nil;RVTokenCurrent.owner=nil;RVTokenCurrent=nil;
}

static NSDictionary *RVTokenOperation(NSString *operation,NSString *owner,NSString *runID) {
    if ([operation isEqual:@"token-export-arm"]) {
        if (!RVTokenInstalled) return @{@"state":@"hooks_unavailable"};
        if (RVTokenCurrent && RVTokenCurrent.deadline>NSProcessInfo.processInfo.systemUptime)
            return @{@"state":@"already_armed"};
        RVTokenClear();
        if (!RVHomeVisible(RVHomeController)) return @{@"state":@"open_home"};
        id provider=RVHomeIdentityProvider(RVHomeController);
        id identity=RVHomeSignedInIdentity(provider);
        if (!identity) return @{@"state":@"signed_in_identity_required"};
        RVTokenRun *r=[RVTokenRun new];
        r.run=NSUUID.UUID.UUIDString;r.owner=owner;r.identity=identity;r.provider=provider;
        r.deadline=NSProcessInfo.processInfo.systemUptime+60;
        RVTokenCurrent=r;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            if (RVTokenCurrent==r) RVTokenClear();
        });
        return @{@"state":@"armed",@"run":r.run};
    }
    RVTokenRun *r=RVTokenCurrent;
    if (!r || ![r.owner isEqual:owner] || ![r.run isEqual:runID]) return @{@"state":@"run_unavailable"};
    if ([operation isEqual:@"token-export-cancel"]) { RVTokenClear();return @{@"state":@"cancelled"}; }
    if (r.deadline<NSProcessInfo.processInfo.systemUptime ||
        !r.identity || RVHomeSignedInIdentity(r.provider)!=r.identity) {
        RVTokenClear();return @{@"state":@"expired_or_identity_changed"};
    }
    if (!r.token) return @{@"state":@"waiting",@"run":r.run};
    NSDictionary *reply=@{@"state":@"received",@"run":r.run,@"access_token":r.token,@"token_type":@"Bearer"};
    r.token=nil;RVTokenClear();
    return reply;
}

static void RVTokenObserve(NSURLRequest *request) {
    if (![request isKindOfClass:NSURLRequest.class]) return;
    NSURL *url=request.URL;
    if (![url.scheme.lowercaseString isEqual:@"https"] || ![request.HTTPMethod isEqual:@"POST"] ||
        ![url.host.lowercaseString isEqual:@"youtubei.googleapis.com"] ||
        ![url.path isEqual:@"/youtubei/v1/browse"]) return;
    NSString *value=[request valueForHTTPHeaderField:@"Authorization"];
    if (![value hasPrefix:@"Bearer "]) return;
    NSString *token=[value substringFromIndex:7];
    NSCharacterSet *allowed=[NSCharacterSet characterSetWithCharactersInString:
        @"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~+/="];
    if (token.length<16 || token.length>16384 ||
        [token rangeOfCharacterFromSet:allowed.invertedSet].location!=NSNotFound) return;
    dispatch_async(dispatch_get_main_queue(),^{
        RVTokenRun *r=RVTokenCurrent;
        if (r && !r.token && r.deadline>NSProcessInfo.processInfo.systemUptime &&
            r.identity && RVHomeSignedInIdentity(r.provider)==r.identity &&
            UIApplication.sharedApplication.applicationState==UIApplicationStateActive) r.token=token;
    });
}

static void RVInstallTokenExport(void) {
    BOOL data=RVHook(@"NSURLSession",@"dataTaskWithRequest:completionHandler:",@"@@:@@?",NO,
        ^id(IMP original,SEL sel) {
        return ^id(id session,NSURLRequest *request,id completion) {
            RVTokenObserve(request);
            return ((id(*)(id,SEL,id,id))original)(session,sel,request,completion);
        };
    });
    BOOL upload=RVHook(@"NSURLSession",@"uploadTaskWithRequest:fromData:completionHandler:",@"@@:@@@?",NO,
        ^id(IMP original,SEL sel) {
        return ^id(id session,NSURLRequest *request,id body,id completion) {
            RVTokenObserve(request);
            return ((id(*)(id,SEL,id,id,id))original)(session,sel,request,body,completion);
        };
    });
    RVTokenInstalled=data || upload;
}

