// SPDX-License-Identifier: MIT
// 21.39.4 Elements preview -> accepted show command -> comments collection.
// Resolve a single already-loaded row on the main queue. Never change a
// continuation, issue a fetch, or log comment text, identifiers or authors.
#include "RVCommentMatch.inc"

@interface RVCommentTap : NSObject
@property(nonatomic,weak) UIView *view;
@property(nonatomic,weak) UIWindow *window;
@property(nonatomic,weak) id playback;
@property(nonatomic,weak) UIViewController *panel;
@property(nonatomic) CGPoint point;
@property(nonatomic) NSTimeInterval time;
@property(nonatomic,copy) NSString *preview;
@property(nonatomic,copy) NSString *video;
@property(nonatomic) BOOL accepted;
@property(nonatomic) BOOL scheduled;
@end
@implementation RVCommentTap @end
static RVCommentTap *RVCommentPending;
static NSMutableDictionary *RVCommentTrace;

static void RVCommentStage(NSString *stage) {
    if (RVEnabled(@"diagnostics")) RVCommentTrace[@"stage"]=stage;
}
static void RVCommentFinish(RVCommentTap *tap,NSString *stage) {
    if (!tap || RVCommentPending!=tap) return;
    RVCommentStage(stage);tap.preview=nil;RVCommentPending=nil;
}
static BOOL RVCommentCurrent(RVCommentTap *tap) {
    return tap && tap==RVCommentPending && tap.window && tap.playback && tap.playback==RVCurrentPlayback &&
        [tap.video isEqual:RVObject(RVCurrentPlayback,"contentVideoID")] && RVOrdinaryContent(RVCurrentPlayback) &&
        UIApplication.sharedApplication.applicationState==UIApplicationStateActive;
}
static void RVCommentRememberTap(id handler) {
    if (!NSThread.isMainThread || !RVCurrentWatch || !RVAdWatchVisible() || !RVOrdinaryContent(RVCurrentPlayback)) return;
    UITapGestureRecognizer *gesture=RVObject(handler,"tapRecognizer");
    if (![gesture isKindOfClass:UITapGestureRecognizer.class] || !gesture.view.window ||
        gesture.view.window!=[(UIViewController *)RVCurrentWatch viewIfLoaded].window) return;
    for (UIResponder *r=gesture.view;r;r=r.nextResponder)
        if ([r isKindOfClass:NSClassFromString(@"YTEngagementPanelViewControllerImpl")] ||
            [r isKindOfClass:NSClassFromString(@"YTEngagementPanelBaseScreenViewControllerImpl")]) return;
    RVCommentTap *tap=[RVCommentTap new];
    tap.view=gesture.view;tap.window=gesture.view.window;tap.point=[gesture locationInView:tap.window];
    tap.playback=RVCurrentPlayback;tap.video=RVObject(tap.playback,"contentVideoID");
    tap.time=NSProcessInfo.processInfo.systemUptime;
    RVCommentPending=tap;
    // Keep only a weak view and the tap location until a panel actually opens.
    __weak RVCommentTap *weakTap=tap;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        RVCommentTap *live=weakTap;if (live) RVCommentFinish(live,@"expired");
    });
}
static NSArray *RVCommentTextNodes(id root) {
    if (!root) return @[];
    // Validate the shared ASDisplayNode accessor ABIs once, not per child.
    static Class textClass,nodeClass;
    static SEL edges[2];static dispatch_once_t once;
    dispatch_once(&once,^{
        textClass=NSClassFromString(@"ASTextNode");nodeClass=NSClassFromString(@"ASDisplayNode");
        for (int i=0;i<2;i++) {
            SEL edge=sel_registerName(i ? "yogaChildren" : "subnodes");
            if ([RVSignature(class_getInstanceMethod(nodeClass,edge)) isEqual:@"@@:"]) edges[i]=edge;
        }
    });
    NSMutableArray *todo=[NSMutableArray arrayWithObject:root],*texts=[NSMutableArray array];
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    for (NSUInteger i=0;i<todo.count;i++) {
        id node=todo[i];if ([seen containsObject:node]) continue;[seen addObject:node];
        if ([node isKindOfClass:textClass]) { [texts addObject:node];continue; }
        if (![node isKindOfClass:nodeClass]) continue;
        for (int j=0;j<2;j++) {
            if (!edges[j]) continue;
            NSArray *children=((id(*)(id,SEL))objc_msgSend)(node,edges[j]);
            if (![children isKindOfClass:NSArray.class]) continue;
            for (id child in children) if (todo.count<128 && ![seen containsObject:child]) [todo addObject:child];
        }
    }
    return texts;
}
static NSString *RVCommentBody(id node) {
    id text=RVObject(node,"attributedText");
    return [text isKindOfClass:NSAttributedString.class] ? RVCommentText([text string]) : nil;
}
static NSString *RVCommentPreviewAtPoint(RVCommentTap *tap) {
    // Resolve only the text actually under the finger, never the adjacent
    // header, another carousel item, or a previously selected preview.
    for (UIView *view=tap.view;view && view!=tap.window;view=view.superview) {
        if ([view isKindOfClass:UICollectionView.class]) break;
        id root=RVObject(view,"asyncdisplaykit_node");
        for (id node in RVCommentTextNodes(root)) {
            if (!RVBool(node,"isNodeLoaded")) continue;
            CALayer *layer=RVObject(node,"layer");
            if (![layer isKindOfClass:CALayer.class] || layer.hidden || !layer.superlayer) continue;
            CGRect frame=[tap.window.layer convertRect:layer.bounds fromLayer:layer];
            if (!CGRectContainsPoint(CGRectInset(frame,-2,-2),tap.point)) continue;
            NSString *text=RVCommentBody(node);
            if (text.length>=8 && text.length<=4096) return text;
        }
        if ([view isKindOfClass:UICollectionViewCell.class]) break;
    }
    return nil;
}
static void RVCommentShowCommand(id command) {
    RVCommentTap *tap=RVCommentPending;
    if (!RVCommentCurrent(tap) || tap.accepted || NSProcessInfo.processInfo.systemUptime-tap.time>.65) return;
    RVCommentTrace=RVEnabled(@"diagnostics") ? [NSMutableDictionary dictionary] : nil;
    tap.preview=RVCommentPreviewAtPoint(tap);
    RVCommentTrace[@"preview_available"]=@(tap.preview!=nil);
    // The native reader at 0x103c39368 uses section identifier and distance.
    // Record only field presence so missing and ignored targets can be told apart.
    NSArray *extensions=RVObject(command,"extensionsCurrentlySet");
    if ([extensions isKindOfClass:NSArray.class] && extensions.count<=32 && RVCan(command,"getExtension:",@"@@:@")) {
        for (id ext in extensions) {
            id endpoint=((id(*)(id,SEL,id))objc_msgSend)(command,sel_registerName("getExtension:"),ext);
            if (!RVCan(endpoint,"hasEngagementPanelExtras",@"B@:")) continue;
            RVCommentTrace[@"endpoint_class"]=NSStringFromClass([endpoint class]);
            id extras=RVBool(endpoint,"hasEngagementPanelExtras") ? RVObject(endpoint,"engagementPanelExtras") : nil;
            id list=RVBool(extras,"hasSectionListEngagementPanelExtras") ? RVObject(extras,"sectionListEngagementPanelExtras") : nil;
            RVCommentTrace[@"section_id_present"]=@(RVBool(list,"hasScrollToItemSectionIdentifier"));
            RVCommentTrace[@"offset_index_present"]=@(RVBool(list,"hasScrollToItemSectionOffsetIndex"));
            RVCommentTrace[@"offset_distance_present"]=@(RVBool(list,"hasScrollToItemSectionOffsetDistance"));
            break;
        }
    }
    RVCommentStage(@"show_command");
}
static BOOL RVCommentPanel(id panel) {
    id identifier=RVObject(panel,"panelIdentifier");
    id name=RVObject(identifier,"identifierString") ?: RVObject(identifier,"tag");
    if (![name isKindOfClass:NSString.class]) return NO;
    NSString *key=[name lowercaseString];
    return [key containsString:@"comment"] && ![key containsString:@"repl"] && ![key containsString:@"composer"];
}
static void RVCommentResolve(RVCommentTap *tap) {
    if (!RVCommentCurrent(tap) || !tap.accepted || !tap.preview) return;
    UIViewController *panel=tap.panel;
    if (panel.viewIfLoaded.window!=tap.window || !RVCommentPanel(panel)) return;
    UICollectionView *list=RVObject(panel,"engagementPanelCollectionView");
    if (![list isKindOfClass:UICollectionView.class] || list.window!=tap.window) { RVCommentStage(@"waiting_for_collection");return; }
    if (list.tracking || list.dragging || list.decelerating) { RVCommentFinish(tap,@"user_scrolled");return; }
    id map=RVObject(RVObject(list,"dataController"),"visibleMap");
    if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@") || !RVCan(map,"numberOfSections",@"q@:") ||
        !RVCan(map,"numberOfItemsInSection:",@"q@:q")) { RVCommentStage(@"map_unavailable");return; }
    NSMutableDictionary *rows=[NSMutableDictionary dictionary];
    NSUInteger inspected=0,allocated=0;
    // Read the immutable presentation map. ASCollectionView's nodeForItem
    // can build missing cells synchronously, so use nodeIfAllocated instead.
    NSInteger mapCount=((NSInteger(*)(id,SEL))objc_msgSend)(map,sel_registerName("numberOfSections"));
    if (mapCount!=list.numberOfSections) { RVCommentStage(@"waiting_for_layout");return; }
    NSInteger sections=MIN(mapCount,64);
    for (NSInteger section=0;section<sections && inspected<64;section++) {
        NSInteger count=[list numberOfItemsInSection:section];
        if (count!=((NSInteger(*)(id,SEL,NSInteger))objc_msgSend)(map,sel_registerName("numberOfItemsInSection:"),section)) {
            RVCommentStage(@"waiting_for_layout");return;
        }
        for (NSInteger item=0;item<count && inspected<64;item++) {
            inspected++;
            NSIndexPath *path=[NSIndexPath indexPathForItem:item inSection:section];
            id element=((id(*)(id,SEL,id))objc_msgSend)(map,sel_registerName("elementForItemAtIndexPath:"),path);
            id node=RVObject(element,"nodeIfAllocated");if (!node) continue;
            allocated++;
            NSMutableArray *texts=[NSMutableArray array];
            for (id child in RVCommentTextNodes(node)) {
                NSString *text=RVCommentBody(child);if (text.length>=8) [texts addObject:text];
            }
            if (texts.count) rows[path]=texts;
        }
    }
    RVCommentTrace[@"inspected"]=@(inspected);RVCommentTrace[@"allocated"]=@(allocated);
    RVCommentTrace[@"rows_with_text"]=@(rows.count);
    BOOL duplicate=NO;NSIndexPath *match=RVCommentUniqueRow(tap.preview,rows,&duplicate);
    if (duplicate) { RVCommentFinish(tap,@"ambiguous");return; }
    if (!match) { RVCommentStage(@"no_matching_row");return; }
    if (map!=RVObject(RVObject(list,"dataController"),"visibleMap") || !RVCommentCurrent(tap)) return;
    UICollectionViewLayoutAttributes *attr=[list.collectionViewLayout layoutAttributesForItemAtIndexPath:match];
    if (!attr || CGRectIsEmpty(attr.frame)) { RVCommentStage(@"waiting_for_layout");return; }
    RVCommentTrace[@"section"]=@(match.section);RVCommentTrace[@"item"]=@(match.item);
    CGFloat top=list.contentOffset.y+list.adjustedContentInset.top;
    if (fabs(CGRectGetMinY(attr.frame)-top)<2) { RVCommentFinish(tap,@"already_aligned");return; }
    [list scrollToItemAtIndexPath:match atScrollPosition:UICollectionViewScrollPositionTop animated:!UIAccessibilityIsReduceMotionEnabled()];
    RVCommentFinish(tap,@"scroll_requested");
    __weak UICollectionView *weakList=list;
    __weak NSDictionary *trace=RVCommentTrace;
    __weak id weakMap=map;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,500*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        UICollectionView *current=weakList;
        if (current.window && trace && trace==RVCommentTrace && weakMap && weakMap==RVObject(RVObject(current,"dataController"),"visibleMap"))
            RVCommentTrace[@"matched_row_visible"]=@([current.indexPathsForVisibleItems containsObject:match]);
    });
}
static void RVCommentSchedule(UIViewController *panel) {
    RVCommentTap *tap=RVCommentPending;
    if (!RVCommentCurrent(tap) || tap.scheduled || !RVCommentPanel(panel)) return;
    tap.panel=panel;tap.scheduled=YES;
    RVCommentStage(@"comments_panel");
    for (NSNumber *delay in @[@120,@360,@750,@1450]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,delay.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (tap!=RVCommentPending) return;
        @try { RVCommentResolve(tap); }
        @catch (NSException *exception) { RVCommentFinish(tap,@"layout_changed"); }
        if (delay.intValue==1450) RVCommentFinish(tap,RVCommentTrace[@"stage"] ?: @"no_target");
    });
}
static void RVInstallCommentPreview(void) {
    for (NSString *name in @[@"YTEngagementPanelViewControllerImpl",@"YTEngagementPanelBaseScreenViewControllerImpl"]) {
        RVHook(name,@"viewDidAppear:",@"v@:B",NO,^id(IMP original,SEL sel) {
            return ^(id panel,BOOL animated) {
                ((void(*)(id,SEL,BOOL))original)(panel,sel,animated);
                if (NSThread.isMainThread && RVCommentPending) RVCommentSchedule(panel);
            };
        });
        RVHook(name,@"updateScrollPositionFromShowCommand:",@"v@:@",NO,^id(IMP original,SEL sel) {
            return ^(id panel,id command) {
                ((void(*)(id,SEL,id))original)(panel,sel,command);
                if (NSThread.isMainThread && command && RVCommentPending) RVCommentSchedule(panel);
            };
        });
    }
}
