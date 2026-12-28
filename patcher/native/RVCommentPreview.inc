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
@property(nonatomic,weak) id map;
@property(nonatomic,weak) id target;
@property(nonatomic,strong) NSIndexPath *path;
@property(nonatomic) NSUInteger moves;
@property(nonatomic) NSUInteger attempts;
@property(nonatomic) BOOL atTouchDown;
@end
@implementation RVCommentTap @end
static RVCommentTap *RVCommentPending;
static NSMutableDictionary *RVCommentTrace;
static NSMutableArray *RVCommentHistory;
static NSUInteger RVCommentSequence;
static char RVCommentStartKey;

static void RVCommentStage(NSString *stage) {
    if (RVEnabled(@"diagnostics")) RVCommentTrace[@"stage"]=stage;
}
static void RVCommentFinish(RVCommentTap *tap,NSString *stage) {
    if (!tap || RVCommentPending!=tap) return;
    if (tap.accepted && RVCommentTrace[@"stage"]) RVCommentTrace[@"last_step"]=RVCommentTrace[@"stage"];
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
    RVCommentTap *start=objc_getAssociatedObject(gesture,&RVCommentStartKey);
    objc_setAssociatedObject(gesture,&RVCommentStartKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (start.preview && start.window==tap.window && start.view==tap.view && start.playback==tap.playback &&
        [start.video isEqual:tap.video] && tap.time-start.time<.8 && hypot(tap.point.x-start.point.x,tap.point.y-start.point.y)<16) {
        tap.preview=start.preview;tap.atTouchDown=YES;
    }
    RVCommentPending=tap;
    // Discard unconsumed taps even if the gesture never opens a panel.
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
static CGRect RVCommentFrame(id node, UIWindow *window, BOOL presenting, const CGPoint *point) {
    if (!window || !RVBool(node,"isNodeLoaded")) return CGRectNull;
    CALayer *layer=RVObject(node,"layer"),*root=window.layer;
    if (![layer isKindOfClass:CALayer.class] || !layer.superlayer) return CGRectNull;
    if (presenting && layer.presentationLayer && root.presentationLayer) {
        layer=layer.presentationLayer;root=root.presentationLayer;
    }
    CALayer *cursor=layer;
    while (cursor && cursor!=root) {
        if (cursor.hidden || cursor.opacity<.05) return CGRectNull;
        if (point && cursor.masksToBounds && !CGRectContainsPoint(cursor.bounds,[cursor convertPoint:*point fromLayer:root]))
            return CGRectNull;
        cursor=cursor.superlayer;
    }
    if (cursor!=root) return CGRectNull;
    return [root convertRect:layer.bounds fromLayer:layer];
}
static NSString *RVCommentHitText(RVCommentTap *tap, BOOL presenting) {
    // Resolve only the text actually under the finger, never the adjacent
    // header, another carousel item, or a previously selected preview.
    CGPoint point=tap.point;
    for (UIView *view=tap.view;view && view!=tap.window;view=view.superview) {
        if ([view isKindOfClass:UICollectionView.class]) break;
        id root=RVObject(view,"asyncdisplaykit_node");
        for (id node in RVCommentTextNodes(root)) {
            CGRect frame=RVCommentFrame(node,tap.window,presenting,&point);
            if (CGRectIsEmpty(frame) || !CGRectContainsPoint(CGRectInset(frame,-2,-2),tap.point)) continue;
            NSString *text=RVCommentBody(node);
            if (text.length>=8 && text.length<=4096 && ![text isEqual:@"Comments"]) return text;
        }
        if ([view isKindOfClass:UICollectionViewCell.class]) break;
    }
    return nil;
}
static NSString *RVCommentPreviewAtPoint(RVCommentTap *tap) {
    // The presentation tree can be detached during a carousel update.
    // Prefer the displayed frame, then try the still-mounted model tree.
    return RVCommentHitText(tap,YES) ?: RVCommentHitText(tap,NO);
}
// The teaser can advance between the initial touch and handleTap. Scope
// the temporary snapshot to exactly the recognizer that received that touch.
static void RVCommentStart(id handler,UIGestureRecognizer *gesture,UITouch *touch) {
    if (!NSThread.isMainThread || ![gesture isKindOfClass:UITapGestureRecognizer.class] ||
        !RVCurrentWatch || !touch.window || touch.window!=[(UIViewController *)RVCurrentWatch viewIfLoaded].window ||
        gesture!=RVObject(handler,"tapRecognizer") || !RVAdWatchVisible() || !RVOrdinaryContent(RVCurrentPlayback)) return;
    RVCommentTap *start=[RVCommentTap new];
    start.view=gesture.view;start.window=touch.window;start.point=[touch locationInView:touch.window];
    start.time=NSProcessInfo.processInfo.systemUptime;
    start.playback=RVCurrentPlayback;start.video=RVObject(start.playback,"contentVideoID");
    start.preview=RVCommentPreviewAtPoint(start);
    objc_setAssociatedObject(gesture,&RVCommentStartKey,start,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UIGestureRecognizer *owner=gesture;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,800*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        UIGestureRecognizer *live=owner;
        if (live && objc_getAssociatedObject(live,&RVCommentStartKey)==start)
            objc_setAssociatedObject(live,&RVCommentStartKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
}
static void RVCommentShowCommand(id command) {
    RVCommentTap *tap=RVCommentPending;
    if (!RVCommentCurrent(tap) || tap.accepted || NSProcessInfo.processInfo.systemUptime-tap.time>.65) return;
    if (RVCommentTrace && RVEnabled(@"diagnostics")) {
        if (!RVCommentHistory) RVCommentHistory=[NSMutableArray array];
        [RVCommentHistory addObject:RVCommentTrace.copy];
        if (RVCommentHistory.count>5) [RVCommentHistory removeObjectAtIndex:0];
    } else RVCommentHistory=nil;
    RVCommentTrace=RVEnabled(@"diagnostics") ? [NSMutableDictionary dictionary] : nil;
    RVCommentTrace[@"sequence"]=@(++RVCommentSequence);
    NSString *end=RVCommentPreviewAtPoint(tap);
    if (!tap.preview) tap.preview=end;
    RVCommentTrace[@"touch_down"]=@(tap.atTouchDown);
    RVCommentTrace[@"changed_during_tap"]=@(tap.atTouchDown && end && ![end isEqual:tap.preview]);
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
static id RVCommentRow(id map,NSIndexPath *path) {
    id element=((id(*)(id,SEL,id))objc_msgSend)(map,sel_registerName("elementForItemAtIndexPath:"),path);
    return RVObject(element,"nodeIfAllocated");
}
static BOOL RVCommentFind(RVCommentTap *tap, UICollectionView *list,id map) {
    if (tap.map==map && tap.path && tap.target && RVCommentSameText(tap.preview,RVCommentBody(tap.target))) return YES;
    tap.path=nil;tap.target=nil;tap.map=nil;
    NSMutableDictionary *rows=[NSMutableDictionary dictionary];
    NSUInteger inspected=0,allocated=0,common=0;
    // Read the immutable presentation map. ASCollectionView's nodeForItem
    // can build missing cells synchronously, so use nodeIfAllocated instead.
    NSInteger mapCount=((NSInteger(*)(id,SEL))objc_msgSend)(map,sel_registerName("numberOfSections"));
    if (mapCount!=list.numberOfSections) { RVCommentStage(@"waiting_for_layout");return NO; }
    NSInteger sections=MIN(mapCount,128);
    const NSUInteger limit=160;
    for (NSInteger section=0;section<sections && inspected<limit;section++) {
        NSInteger count=[list numberOfItemsInSection:section];
        if (count!=((NSInteger(*)(id,SEL,NSInteger))objc_msgSend)(map,sel_registerName("numberOfItemsInSection:"),section)) {
            RVCommentStage(@"waiting_for_layout");return NO;
        }
        for (NSInteger item=0;item<count && inspected<limit;item++) {
            inspected++;
            NSIndexPath *path=[NSIndexPath indexPathForItem:item inSection:section];
            id node=RVCommentRow(map,path);if (!node) continue;
            allocated++;
            NSMutableArray *texts=[NSMutableArray array];
            for (id child in RVCommentTextNodes(node)) {
                NSString *text=RVCommentBody(child);if (text.length<8) continue;
                [texts addObject:text];
                if (RVCommentTrace) {
                    NSUInteger length=[text commonPrefixWithString:tap.preview options:NSLiteralSearch].length;
                    common=MAX(common,length);
                }
            }
            if (texts.count) rows[path]=texts;
        }
    }
    RVCommentTrace[@"inspected"]=@(inspected);RVCommentTrace[@"allocated"]=@(allocated);
    RVCommentTrace[@"rows_with_text"]=@(rows.count);
    RVCommentTrace[@"common_prefix_length"]=@(common);
    RVCommentTrace[@"preview_length"]=@(tap.preview.length);
    BOOL duplicate=NO;NSIndexPath *match=RVCommentUniqueRow(tap.preview,rows,&duplicate);
    if (duplicate) { RVCommentFinish(tap,@"ambiguous");return NO; }
    if (!match) { RVCommentStage(@"no_matching_row");return NO; }
    if (map!=RVObject(RVObject(list,"dataController"),"visibleMap") || !RVCommentCurrent(tap)) return NO;
    for (id node in RVCommentTextNodes(RVCommentRow(map,match))) {
        NSString *text=RVCommentBody(node);
        if (!RVCommentSameText(tap.preview,text)) continue;
        tap.path=match;tap.map=map;tap.target=node;
        RVCommentTrace[@"section"]=@(match.section);RVCommentTrace[@"item"]=@(match.item);
        RVCommentTrace[@"exact"]=@([tap.preview isEqual:text]);
        return YES;
    }
    RVCommentStage(@"waiting_for_text");return NO;
}
static void RVCommentResolve(RVCommentTap *tap, BOOL finalCheck) {
    if (!RVCommentCurrent(tap) || !tap.accepted || !tap.preview) return;
    UIViewController *panel=tap.panel;
    if (panel.viewIfLoaded.window!=tap.window || !RVCommentPanel(panel)) { RVCommentStage(@"waiting_for_panel");return; }
    UICollectionView *list=RVObject(panel,"engagementPanelCollectionView");
    if (![list isKindOfClass:UICollectionView.class] || list.window!=tap.window) { RVCommentStage(@"waiting_for_collection");return; }
    if (list.tracking || list.dragging || list.decelerating) { RVCommentFinish(tap,@"user_scrolled");return; }
    CGRect listFrame=[list convertRect:list.bounds toView:tap.window];
    CGRect viewport=CGRectIntersection(tap.window.bounds,listFrame);
    for (UIView *parent=list.superview;parent && parent!=tap.window;parent=parent.superview) {
        if (parent.hidden || parent.alpha<.05) { RVCommentStage(@"waiting_for_panel");return; }
        if (parent.clipsToBounds || parent==panel.viewIfLoaded)
            viewport=CGRectIntersection(viewport,[parent convertRect:parent.bounds toView:tap.window]);
    }
    if (CGRectIsEmpty(viewport) || viewport.size.height<160) { RVCommentStage(@"waiting_for_layout");return; }
    id map=RVObject(RVObject(list,"dataController"),"visibleMap");
    if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@") || !RVCan(map,"numberOfSections",@"q@:") ||
        !RVCan(map,"numberOfItemsInSection:",@"q@:q")) { RVCommentStage(@"map_unavailable");return; }
    RVCommentTrace[@"attempts"]=@(++tap.attempts);
    if (!RVCommentFind(tap,list,map)) return;
    NSIndexPath *path=tap.path;
    UICollectionViewLayoutAttributes *attr=[list.collectionViewLayout layoutAttributesForItemAtIndexPath:path];
    if (!attr || CGRectIsEmpty(attr.frame) || map!=RVObject(RVObject(list,"dataController"),"visibleMap")) {
        RVCommentStage(@"waiting_for_layout");return;
    }
    // Align the whole comment, including avatar and author, directly below
    // the current header. Re-measure after the filter strip collapses.
    CGFloat h=viewport.size.height;
    UIEdgeInsets insets=list.adjustedContentInset;
    CGFloat edge=0;
    BOOL hasHeader=NO;
    for (NSString *name in @[@"currentHeaderView",@"elementHeaderView",@"headerView"]) {
        UIView *header=RVObject(panel.viewIfLoaded,name.UTF8String);
        if (![header isKindOfClass:UIView.class] || header.window!=tap.window || header.hidden || header.alpha<.05) continue;
        CGRect frame=[header convertRect:header.bounds toView:tap.window];
        if (CGRectIsEmpty(frame) || CGRectGetMaxY(frame)>=CGRectGetMidY(viewport)) continue;
        edge=CGRectGetMaxY(frame);hasHeader=YES;break;
    }
    CGFloat top=RVCommentTop(CGRectGetMinY(viewport),edge,CGRectGetMinY(listFrame)+insets.top,hasHeader);
    CGFloat bottom=CGRectGetMaxY(viewport)-MIN(94.0,h*.18);
    if (!isfinite(top) || top>=bottom) { RVCommentStage(@"waiting_for_layout");return; }
    CGRect row=[list convertRect:attr.frame toView:tap.window];
    CGRect text=RVCommentFrame(tap.target,tap.window,NO,NULL);
    BOOL visible=[list.indexPathsForVisibleItems containsObject:path];
    BOOL mounted=!CGRectIsEmpty(text) && visible && CGRectIntersectsRect(text,row);
    BOOL readable=mounted && RVCommentReadable(text.origin.y,text.size.height,top,bottom);
    BOOL aligned=RVCommentAtTop(row.origin.y,top);
    RVCommentTrace[@"row_top_delta"]=@(round(row.origin.y-top));
    RVCommentTrace[@"header_measured"]=@(hasHeader);
    RVCommentTrace[@"top_aligned"]=@(aligned && readable);
    RVCommentTrace[@"matched_row_visible"]=@(visible);
    RVCommentTrace[@"text_attached"]=@(mounted);
    RVCommentTrace[@"text_readable"]=@(readable);
    RVCommentTrace[@"text_y"]=mounted ? @(round(text.origin.y)) : (id)NSNull.null;
    RVCommentTrace[@"safe_top"]=@(round(top));RVCommentTrace[@"safe_bottom"]=@(round(bottom));
    RVCommentTrace[@"offset"]=@(round(list.contentOffset.y));
    RVCommentTrace[@"moves"]=@(tap.moves);
    if (aligned) { RVCommentStage(readable ? @"row_at_top" : @"waiting_for_text");return; }
    CGFloat offset=RVCommentOffset(list.contentOffset.y,row.origin.y,top,-insets.top,
        list.contentSize.height-list.bounds.size.height+insets.bottom);
    if (!isfinite(offset)) { RVCommentStage(@"waiting_for_layout");return; }
    if (fabs(offset-list.contentOffset.y)<=1) {
        RVCommentStage(readable ? @"scroll_limit" : @"waiting_for_text");return;
    }
    if (finalCheck || tap.moves>=3) { RVCommentStage(@"position_unconfirmed");return; }
    tap.moves++;RVCommentTrace[@"moves"]=@(tap.moves);
    RVCommentStage(@"scroll_requested");
    [list setContentOffset:CGPointMake(list.contentOffset.x,offset) animated:NO];
}
static __weak UIViewController *RVCommentLastPanel;
static void RVCommentSchedule(UIViewController *panel) {
    RVCommentTap *tap=RVCommentPending;
    if (!RVCommentCurrent(tap) || !RVCommentPanel(panel)) return;
    RVCommentLastPanel=panel;
    if (tap.scheduled) {
        if (panel.viewIfLoaded.window==tap.window && tap.panel.viewIfLoaded.window!=tap.window) tap.panel=panel;
        return;
    }
    tap.panel=panel;tap.scheduled=YES;
    RVCommentStage(@"comments_panel");
    for (NSNumber *delay in @[@150,@390,@760,@1300,@1900]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,delay.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (tap!=RVCommentPending) return;
        BOOL last=delay.intValue==1900;
        @try { RVCommentResolve(tap,last); }
        @catch (NSException *exception) { RVCommentFinish(tap,@"layout_changed"); }
        if (last) RVCommentFinish(tap,RVCommentTrace[@"stage"] ?: @"no_target");
    });
}
static void RVCommentAccepted(RVCommentTap *tap) {
    tap.accepted=YES;
    // A cached comments panel may skip the native update/appearance pair.
    if (!tap.scheduled) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,220*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        UIViewController *panel=RVCommentLastPanel;
        if (tap==RVCommentPending && !tap.scheduled && panel && panel.viewIfLoaded.window==tap.window)
            RVCommentSchedule(panel);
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
