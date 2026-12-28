// SPDX-License-Identifier: MIT
// Run an ordinary Home refresh in the signed-in app. Only report structural
// evidence. The app retains responsibility for SSO and the network task.
@interface RVHomeRun : NSObject
@property(nonatomic,weak) id controller;
@property(nonatomic,weak) id provider;
@property(nonatomic,weak) id identity;
@property(nonatomic,weak) id request;
@property(nonatomic,weak) NSURLRequest *http;
@property(nonatomic) BOOL authorizerResolved;
@property(nonatomic,copy) NSString *runID;
@property(nonatomic,copy) NSString *state;
@property(nonatomic) NSUInteger requestBytes;
@property(nonatomic) NSUInteger responseBytes;
@property(nonatomic) BOOL hasContents;
@end
@implementation RVHomeRun @end

static __weak UIViewController *RVHomeController;
static RVHomeRun *RVHomeCurrent;
static BOOL RVHomeInstalled;
static NSString *const RVHomeID = @"FEwhat_to_watch";

static BOOL RVHomeVisible(UIViewController *controller) {
    return controller.isViewLoaded && controller.view.window &&
        RVBool(controller,"isTopBrowseViewController") &&
        [RVObject(controller,"browseIdentifier") isEqual:RVHomeID];
}

static id RVHomeIdentityProvider(UIViewController *controller) {
    id service = RVObject(controller,"service");
    Class base = NSClassFromString(@"YTBaseInnerTubeRequestService");
    if (!base || ![service isKindOfClass:base]) return nil;
    Ivar field = class_getInstanceVariable(base,"_requestFactory");
    const char *encoding = field ? ivar_getTypeEncoding(field) : NULL;
    if (!encoding || strcmp(encoding,"@\"YTInnerTubeRequestFactory\"")) return nil;
    id factory = object_getIvar(service,field);
    return RVObject(factory,"identityProvider");
}

static id RVHomeSignedInIdentity(id provider) {
    if (!RVBool(provider,"isSignedIn") || !RVCan(provider,"isIncognitoActive",@"B@:") ||
        RVBool(provider,"isIncognitoActive")) return nil;
    id identity = RVObject(provider,"activeIdentity");
    if (!RVQueueClass(identity,@"YTIdentity") || !RVObject(identity,"authorization")) return nil;
    return identity;
}

static NSDictionary *RVHomeSnapshot(RVHomeRun *run) {
    if (!run) return @{@"state":@"idle"};
    return @{@"run":run.runID,@"state":run.state,@"service":@68,@"browse_id":RVHomeID,
             @"request_bytes":@(run.requestBytes),@"response_bytes":@(run.responseBytes),
             @"has_contents":@(run.hasContents),@"signed_in":@YES,
             @"authorizer_resolved":@(run.authorizerResolved)};
}

static void RVHomeStop(void) {
    @synchronized(RVHomeRun.class) {
        RVHomeCurrent = nil;
    }
}

static NSDictionary *RVHomeRefresh(void) {
    if (!RVHomeInstalled) return @{@"state":@"unsupported_build"};
    UIViewController *controller = RVHomeController;
    if (!RVHomeVisible(controller)) return @{@"state":@"open_home"};
    id proto = RVObject(controller,"request");
    if (!RVQueueClass(proto,@"YTIBrowseRequest") || ![RVObject(proto,"browseId") isEqual:RVHomeID] ||
        RVQueuePresent(proto,@"continuation")) return @{@"state":@"home_request_unavailable"};
    id provider = RVHomeIdentityProvider(controller);
    if (!provider) return @{@"state":@"identity_provider_unavailable"};
    id identity = RVHomeSignedInIdentity(provider);
    if (!identity) return @{@"state":@"signed_in_identity_required"};
    if (!RVCan(controller,"makeRefreshRequest",@"v@:")) return @{@"state":@"unsupported_controller"};
    RVHomeRun *run = [RVHomeRun new];
    run.controller = controller;
    run.provider = provider;
    run.identity = identity;
    run.runID = NSUUID.UUID.UUIDString;
    run.state = @"waiting_for_request";
    @synchronized(RVHomeRun.class) {
        if ([RVHomeCurrent.state hasPrefix:@"waiting_"] || [RVHomeCurrent.state isEqual:@"checking_identity"])
            return @{@"state":@"busy"};
        RVHomeCurrent = run;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        @synchronized(RVHomeRun.class) {
            if (run == RVHomeCurrent && [run.state hasPrefix:@"waiting_"]) run.state = @"timeout";
        }
    });
    ((void(*)(id,SEL))objc_msgSend)(controller,sel_registerName("makeRefreshRequest"));
    @synchronized(RVHomeRun.class) { return RVHomeSnapshot(run); }
}

static NSDictionary *RVHomeReport(void) {
    @synchronized(RVHomeRun.class) { return RVHomeSnapshot(RVHomeCurrent); }
}

static void RVHomeObserveRequest(id request, NSURLRequest *http) {
    @synchronized(RVHomeRun.class) {
        RVHomeRun *run = RVHomeCurrent;
        if (![run.state isEqual:@"waiting_for_request"] || !run.identity ||
            RVObject(request,"identity") != run.identity || !RVBool(request,"skipCacheLookup")) return;
        id proto = RVObject(request,"unserializedBody");
        if (!RVQueueClass(proto,@"YTIBrowseRequest") || ![RVObject(proto,"browseId") isEqual:RVHomeID] ||
            RVQueuePresent(proto,@"continuation") || ![http.HTTPMethod isEqual:@"POST"] ||
            ![http.URL.path isEqual:@"/youtubei/v1/browse"]) return;
        run.request = request;
        run.http = http;
        run.requestBytes = http.HTTPBody.length;
        run.state = @"waiting_for_response";
    }
}

static void RVHomeObserveResponse(id request, id response, NSUInteger size) {
    @synchronized(RVHomeRun.class) {
        RVHomeRun *run = RVHomeCurrent;
        if (!request || request != run.request || ![run.state isEqual:@"waiting_for_response"]) return;
        if (!RVQueueClass(response,@"YTIBrowseResponse")) {
            run.state = @"unexpected_response";
            return;
        }
        run.responseBytes = size;
        run.hasContents = RVQueuePresent(response,@"contents");
        run.state = @"checking_identity";
        dispatch_async(dispatch_get_main_queue(),^{
            @synchronized(RVHomeRun.class) {
                if (run != RVHomeCurrent || ![run.state isEqual:@"checking_identity"]) return;
                if (!run.authorizerResolved) {
                    run.state = @"authorizer_unconfirmed";
                } else if (!run.identity || RVHomeSignedInIdentity(run.provider) != run.identity) {
                    run.state = @"identity_changed";
                } else if (!RVHomeVisible(run.controller)) {
                    run.state = @"home_closed";
                } else {
                    run.state = run.hasContents ? @"received" : @"no_contents";
                }
            }
        });
    }
}

static void RVInstallNativeHome(void) {
    BOOL appeared = RVHook(@"YTBrowseViewController",@"viewDidAppear:",@"v@:B",NO,^id(IMP original,SEL sel) {
        return ^(UIViewController *controller,BOOL animated) {
            ((void(*)(id,SEL,BOOL))original)(controller,sel,animated);
            if ([RVObject(controller,"browseIdentifier") isEqual:RVHomeID]) RVHomeController = controller;
        };
    });
    BOOL built = RVHook(@"YTInnerTubeServiceImpl",
        @"URLRequestWithRequest:method:timeoutInterval:cacheKeysForStreamingResponsesFoundInCache:",
        @"@@:@@d@",NO,^id(IMP original,SEL sel) {
        return ^id(id service,id request,id method,double timeout,id keys) {
            id http = ((id(*)(id,SEL,id,id,double,id))original)(service,sel,request,method,timeout,keys);
            if ([http isKindOfClass:NSURLRequest.class]) RVHomeObserveRequest(request,http);
            return http;
        };
    });
    // Observe only the success of the app's own authorizer lookup for this request.
    BOOL authorized = RVHook(@"YTInnerTubeServiceImpl",@"ssoAuthorizationFromIdentity:serviceURL:",
        @"@@:@@",NO,^id(IMP original,SEL sel) {
        return ^id(id service,id identity,id http) {
            id authorizer = ((id(*)(id,SEL,id,id))original)(service,sel,identity,http);
            @synchronized(RVHomeRun.class) {
                RVHomeRun *run = RVHomeCurrent;
                if (http && http == run.http && identity && identity == run.identity &&
                    [run.state isEqual:@"waiting_for_response"]) {
                    run.authorizerResolved = authorizer != nil;
                }
            }
            return authorizer;
        };
    });
    BOOL parsed = RVHook(@"YTInnerTubeServiceImpl",
        @"processProtoResponseWithRequest:requestState:checkResponseForCachability:response:responseSize:responseStatistics:",
        @"v@:@@B@Q@",NO,^id(IMP original,SEL sel) {
        return ^(id service,id request,id state,BOOL cacheable,id response,NSUInteger size,id statistics) {
            ((void(*)(id,SEL,id,id,BOOL,id,NSUInteger,id))original)(service,sel,request,state,cacheable,response,size,statistics);
            RVHomeObserveResponse(request,response,size);
        };
    });
    RVHomeInstalled = appeared && built && authorized && parsed;
}
