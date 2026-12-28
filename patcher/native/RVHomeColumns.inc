// SPDX-License-Identifier: MIT
// YouTube 21.39.4 Home. Keep the native collection, sections, and Texture
// elements. Only the layout projection and measured video widths change.
#include "RVHomeGeometry.h"
#include "RVHomeRoles.inc"

@interface RVHomeMeasure : NSObject
@property(nonatomic,copy) NSDictionary<NSIndexPath *,NSNumber *> *roles;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,NSNumber *> *heights;
@property(nonatomic) CGFloat width;
@property(nonatomic) int columns;
@property(nonatomic) NSUInteger videos;
@end
@implementation RVHomeMeasure @end

@interface RVHomePlan : NSObject
@property(nonatomic,copy) NSArray<UICollectionViewLayoutAttributes *> *all;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,UICollectionViewLayoutAttributes *> *cells;
@property(nonatomic) CGSize size;
@property(nonatomic) NSUInteger pairs;
@end
@implementation RVHomePlan @end

@class RVHomeMotion,RVHomePreview;
@interface RVHomeState : NSObject
@property(nonatomic,weak) UIViewController *owner;
@property(nonatomic,weak) UICollectionView *list;
@property(nonatomic,weak) UICollectionViewLayout *layout;
@property(atomic,strong) RVHomeMeasure *measure;
@property(nonatomic,strong) RVHomePlan *plan;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,UICollectionViewLayoutAttributes *> *mounts;
@property(nonatomic,strong) NSMutableDictionary<NSNumber *,RVHomePlan *> *seenLayouts;
@property(nonatomic) NSUInteger seenGeneration,previewVideos,enteringVideos,mountedVideos;
@property(nonatomic) CGFloat seenWidth,endpointError;
@property(nonatomic) NSUInteger endpointChecks,missingVideos;
@property(nonatomic) NSUInteger measuredHeights;
@property(nonatomic) NSUInteger reclaimedText,reattachedText,visibleTitles;
@property(nonatomic,copy) NSArray *retryPaths;
@property(nonatomic) NSUInteger retryCount;
@property(nonatomic) BOOL retryPending;
@property(nonatomic,strong) NSHashTable<UIView *> *inlineNodes;
@property(nonatomic,strong) NSHashTable<UIView *> *inlineBoxes;
@property(nonatomic) NSUInteger inlineBoxFits;
@property(nonatomic) NSUInteger inlineFits;
@property(nonatomic,strong) NSMapTable *known;
@property(nonatomic) BOOL busy,queued,dirty,changing,checking;
@property(nonatomic) NSUInteger serial,revision,generation,requests;
@property(nonatomic) NSUInteger lastVideoCount;
@property(nonatomic,strong) RVHomeMotion *motion;
@property(nonatomic,strong) RVHomePreview *preview;
@property(nonatomic) NSUInteger movedMenus,previewSteps,liveLabels;
@property(nonatomic) NSUInteger anchoredOverlays,measuredTargets;
@property(nonatomic) NSUInteger trackedFrames,presentedSteps;
@property(nonatomic) NSUInteger advancingSteps,returningSteps;
@property(nonatomic) CGFloat displayedWidth;
@property(nonatomic,strong) NSMapTable *captionMetrics;
@property(nonatomic) NSUInteger animatedCards,compactCards,inspectedCards;
@property(nonatomic,copy) NSString *cardStage;
@property(nonatomic,strong) NSHashTable<UICollectionViewCell *> *styled;
@property(nonatomic) BOOL styling;
@property(nonatomic,copy) NSString *projection;
@property(nonatomic,copy) NSString *stage;
@end
@implementation RVHomeState @end
static char RVHomeKey;
static BOOL RVHomeHooksReady;
static RVHomeState *RVHomeGet(id target) {
    return target ? objc_getAssociatedObject(target,&RVHomeKey) : nil;
}
static NSUInteger RVHomeGeneration(id owner) {
    RVAdDisplayState *state=objc_getAssociatedObject(owner,RVAdDisplayKey);
    return state.generation;
}
static CGFloat RVHomeWidth(UICollectionView *list) {
    UIEdgeInsets inset=list.adjustedContentInset;
    return MAX(0,list.bounds.size.width-inset.left-inset.right);
}
static int RVHomeColumns(UICollectionView *list) {
    RVHomeMeasure *measure=RVHomeGet(list).measure;
    return measure ? measure.columns : 1;
}
static int RVHomeMaxColumns(UICollectionView *list) {
    return hcPhoneColumns(RVHomeWidth(list));
}
static BOOL RVHomeSurface(id owner) {
    NSString *surface=RVDAUIOwnerSurface(owner,NO,NULL);
    if (surface) return [surface isEqual:@"home"];
    NSArray *sections=RVObject(owner,"sectionControllers");
    if ([sections isKindOfClass:NSArray.class]) {
        for (NSUInteger i=0;i<MIN(sections.count,4u);i++) {
            surface=RVDAUIOwnerSurface(sections[i],NO,NULL);
            if (surface) return [surface isEqual:@"home"];
        }
    }
    return NO;
}
static BOOL RVHomeEligible(id owner,UICollectionView *list) {
    if (!RVHomeHooksReady || !NSThread.isMainThread || ![owner isKindOfClass:NSClassFromString(@"YTAppCollectionViewController")] ||
        ![list isKindOfClass:NSClassFromString(@"YTAsyncCollectionView")] || !list.window ||
        ![list.collectionViewLayout isKindOfClass:NSClassFromString(@"YTTopAlignGridCollectionViewLayout")] ||
        !RVCan(list,"relayoutItems",@"v@:") || list!=RVObject(owner,"collectionView") ||
        list.window!=[(UIViewController *)owner viewIfLoaded].window || !RVHomeSurface(owner)) return NO;
    return YES;
}
static id RVHomeEntry(id controller,NSUInteger index) {
    id model=RVObject(controller,"viewModel");
    if (!RVCan(model,"entryAtIndex:",@"@@:Q")) return nil;
    return ((id(*)(id,SEL,NSUInteger))objc_msgSend)(model,sel_registerName("entryAtIndex:"),index);
}
static BOOL RVHomeUpdating(UICollectionView *list) {
    return list.hasUncommittedUpdates || RVBool(list,"isProcessingUpdates");
}
// Publish one immutable snapshot outside sizing and layout callbacks.
// Only target single-entry sections. Multi-item sections retain their own
// layout, including any nested horizontal carousels.
static RVHomeMeasure *RVHomeMeasureList(RVHomeState *state,int columns) {
    UICollectionView *list=state.list;
    NSArray *sections=RVObject(state.owner,"sectionControllers");
    if (![sections isKindOfClass:NSArray.class] || (NSInteger)sections.count!=list.numberOfSections) return nil;
    NSMutableDictionary *roles=[NSMutableDictionary dictionary];
    NSUInteger videos=0;
    for (NSUInteger i=0;i<sections.count;i++) {
        id section=sections[i];
        if ([list numberOfItemsInSection:(NSInteger)i]!=1 || !RVCan(section,"numberOfItems",@"q@:") ||
            ((NSInteger(*)(id,SEL))objc_msgSend)(section,sel_registerName("numberOfItems"))!=1) continue;
        id entry=RVHomeEntry(section,0);
        if (!entry) continue;
        NSNumber *role=[state.known objectForKey:entry];
        if (!role) {
            role=@(RVHomeRoleForEntry(entry));
            [state.known setObject:role forKey:entry];
        }
        if (role.integerValue==HCVideo) videos++;
        if (role.integerValue!=HCFull) roles[[NSIndexPath indexPathForItem:0 inSection:(NSInteger)i]]=role;
    }
    state.lastVideoCount=videos;
    RVHomeMeasure *result=[RVHomeMeasure new];
    result.columns=columns;result.width=RVHomeWidth(list);result.roles=roles;result.videos=videos;
    return result;
}
static void RVHomeRequestColumns(id owner,UICollectionView *list,int columns,CGPoint point);
static void RVHomeVerify(RVHomeState *state);
static NSIndexPath *RVHomeAnchor(UICollectionView *list,CGPoint point);
#include "RVHomeLayout.inc"
#include "RVHomeInline.inc"
#include "RVHomeCard.inc"
#include "RVHomeReflow.inc"
#include "RVHomeInteractive.inc"
#include "RVHomePinch.inc"
#include "RVHomeMotion.inc"
// Keep the preference local to this Home collection. A refresh or a
// pagination batch gets a fresh mapping after Texture commits its changes.
static void RVHomeRemeasure(RVHomeState *state,RVHomeMeasure *measure) {
    UICollectionView *list=state.list;
    RVHomeMeasure *prior=state.measure;
    if (!measure || !prior || state.dirty || ![prior.roles isEqual:measure.roles] ||
        fabs(prior.width-measure.width)>.5) state.plan=nil;
    state.measure=measure;
    if (!measure) RVHomeClearCards(state);
    if (!list || list.collectionViewLayout!=state.layout) return;
    ((void(*)(id,SEL))objc_msgSend)(list,sel_registerName("relayoutItems"));
    // Texture's relayoutItems already invalidates the flow layout after
    // measurement. Avoid the extra early pass with the previous widths.
    [list setNeedsLayout];
}
static void RVHomeRestore(RVHomeState *state,NSString *reason) {
    state.serial++;state.changing=NO;state.stage=reason;
    RVHomeEndPreview(state,NO);
    RVHomeCancelMotion(state);
    if (state.measure) RVHomeRemeasure(state,nil);
}
static void RVHomeSync(RVHomeState *state);
static void RVHomeQueueSync(RVHomeState *state) {
    if (!state || !state.measure || state.queued) return;
    state.queued=YES;
    __weak RVHomeState *weak=state;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,80*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        RVHomeState *s=weak;s.queued=NO;
        if (!s.measure || !s.list.window || s!=RVHomeGet(s.list)) return;
        if (s.changing || RVHomeUpdating(s.list)) { RVHomeQueueSync(s);return; }
        @try { RVHomeSync(s); }
        @catch (NSException *ex) { RVHomeRestore(s,@"refresh_unavailable"); }
    });
}
static void RVHomeVerify(RVHomeState *state) {
    state.checking=YES;
    NSUInteger revision=++state.revision;
    __weak RVHomeState *weak=state;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,850*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        RVHomeState *s=weak;
        if (!s || revision!=s.revision) return;
        s.checking=NO;
        if (!s.measure || !s.list.window || s!=RVHomeGet(s.list)) return;
        if (RVHomeUpdating(s.list) || s.dirty) { RVHomeQueueSync(s);return; }
        if (!s.plan) RVHomeRestore(s,@"native_width_restored");
        else if (!s.plan.pairs) RVHomeRestore(s,@"no_adjacent_tiles");
        else s.stage=@"home_grid_ready";
    });
}
static void RVHomeSync(RVHomeState *state) {
    UICollectionView *list=state.list;id owner=state.owner;
    RVHomeMeasure *old=state.measure;
    if (!old) return;
    if (!RVHomeEligible(owner,list) || list.collectionViewLayout!=state.layout) {
        RVHomeRestore(state,@"surface_changed");return;
    }
    int columns=MIN(old.columns,RVHomeMaxColumns(list));
    if (columns<2) { RVHomeRestore(state,@"width_changed");return; }
    NSUInteger generation=RVHomeGeneration(owner);
    BOOL changed=generation!=state.generation;
    if (changed) [state.known removeAllObjects];
    RVHomeMeasure *next=RVHomeMeasureList(state,columns);
    state.dirty=NO;
    if (!next || !next.videos) { RVHomeRestore(state,@"no_video_sections");return; }
    state.generation=generation;
    if (changed || old.columns!=columns || fabs(old.width-next.width)>.5 || ![old.roles isEqual:next.roles]) {
        state.stage=@"refreshing_grid";RVHomeRemeasure(state,next);
    } else if (!state.plan) [state.layout invalidateLayout];
    else RVHomeStyleCards(state);
    RVHomeVerify(state);
}
static HCFrame RVHomeFrame(CGRect f) {
    return (HCFrame){f.origin.x,f.origin.y,f.size.width,f.size.height};
}
static NSIndexPath *RVHomeAnchor(UICollectionView *list,CGPoint point) {
    CGFloat best=CGFLOAT_MAX;NSIndexPath *result=nil;
    for (NSIndexPath *path in list.indexPathsForVisibleItems) {
        CGRect f=[list.collectionViewLayout layoutAttributesForItemAtIndexPath:path].frame;
        if (f.size.height<24) continue;
        CGFloat dx=MAX(0,MAX(CGRectGetMinX(f)-point.x,point.x-CGRectGetMaxX(f)));
        CGFloat dy=MAX(0,MAX(CGRectGetMinY(f)-point.y,point.y-CGRectGetMaxY(f)));
        CGFloat distance=hypot(dx,dy);
        if (distance<best) { best=distance;result=path; }
    }
    return result;
}
static void RVHomeCommit(RVHomeState *s,int columns,CGPoint point) {
    UICollectionView *list=s.list;id owner=s.owner;
    if (!RVHomeEligible(owner,list) || list.collectionViewLayout!=s.layout ||
        columns<1 || columns>RVHomeMaxColumns(list) || list.tracking || list.dragging ||
        RVHomeUpdating(list)) { s.stage=@"pinch_interrupted";return; }
    if (list.decelerating) [list setContentOffset:list.contentOffset animated:NO];
    NSArray *sections=RVObject(owner,"sectionControllers");
    if (![sections isKindOfClass:NSArray.class] || (NSInteger)sections.count!=list.numberOfSections) return;
    NSIndexPath *path=s.preview.anchor ?: RVHomeAnchor(list,point);
    if (!path || (NSUInteger)path.section>=sections.count) return;
    id section=sections[path.section];
    __weak id entry=RVHomeEntry(section,(NSUInteger)path.item);
    HCFrame before=RVHomeFrame([s.layout layoutAttributesForItemAtIndexPath:path].frame);
    CGFloat old=list.contentOffset.y,focus=point.y-old;
    NSUInteger generation=RVHomeGeneration(owner);
    RVHomeMeasure *next=nil;
    if (columns>1) {
        if (s.generation!=generation) [s.known removeAllObjects];
        next=RVHomeMeasureList(s,columns);
        if (!next || next.videos<2) { s.stage=@"no_video_pair";return; }
    }
    s.generation=generation;s.dirty=NO;s.changing=YES;
    s.stage=columns==1 ? @"native_single_column" : @"measuring_tiles";
    NSUInteger serial=++s.serial;
    RVHomePlan *previousPlan=s.plan;
    BOOL wasTile=[s.measure.roles[path] integerValue]==HCVideo;
    RVHomeBeginMotion(s,point);
    [UIView performWithoutAnimation:^{ RVHomeRemeasure(s,next); }];
    if (next) RVHomeVerify(s);
    // Check for readiness several times, but commit exactly one offset.
    __block BOOL finished=NO;
    for (NSNumber *ms in @[@16,@38,@72,@130,@220,@360,@510]) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,ms.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            if (finished || serial!=s.serial || RVHomeGet(list)!=s) return;
            BOOL last=ms.intValue==510;
            if (list.tracking || list.dragging || list.decelerating || !list.window ||
                generation!=RVHomeGeneration(owner) || list.collectionViewLayout!=s.layout) {
                finished=YES;s.changing=NO;RVHomeCancelMotion(s);return;
            }
            if (RVHomeUpdating(list)) {
                if (last) { finished=YES;s.changing=NO;RVHomeCancelMotion(s); }
                return;
            }
            [UIView performWithoutAnimation:^{ [list layoutIfNeeded]; }];
            if (next && (!s.plan || ![s.projection isEqual:@"paired"] || s.plan==previousPlan)) {
                if (!last) return;
                finished=YES;RVHomeRestore(s,@"transition_width_timeout");return;
            }
            NSArray *now=RVObject(owner,"sectionControllers");
            if (!entry || ![now isKindOfClass:NSArray.class] || (NSUInteger)path.section>=now.count ||
                now[path.section]!=section || path.section>=list.numberOfSections ||
                path.item>=[list numberOfItemsInSection:path.section] ||
                entry!=RVHomeEntry(section,(NSUInteger)path.item)) {
                finished=YES;s.changing=NO;RVHomeCancelMotion(s);return;
            }
            HCFrame after=RVHomeFrame([s.layout layoutAttributesForItemAtIndexPath:path].frame);
            if (after.h<1 || (!next && wasTile && after.w<RVHomeWidth(list)-2)) {
                if (!last) return;
                finished=YES;s.changing=NO;RVHomeCancelMotion(s);return;
            }
            finished=YES;
            UIEdgeInsets insets=list.adjustedContentInset;
            CGFloat y=hcOffset(before,after,old,focus,-insets.top,list.contentSize.height-list.bounds.size.height+insets.bottom);
            [UIView performWithoutAnimation:^{
                if (fabs(y-list.contentOffset.y)>.5) [list setContentOffset:CGPointMake(list.contentOffset.x,y) animated:NO];
                [list layoutIfNeeded];RVHomeStyleCards(s);
            }];
            RVHomeFinishMotion(s);
            // Measurement and scroll correction are finished. The remaining
            // decorative animation must never gate the next touch sequence.
            s.changing=NO;
            for (UIView *box in s.inlineBoxes.allObjects) RVHomeQueueBox(box);
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,315*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                if (serial==s.serial) RVHomeStyleCards(s);
            });
        });
    }
}
static void RVHomeRequestColumns(id owner,UICollectionView *list,int columns,CGPoint point) {
    RVHomeState *state=RVHomeGet(list);
    if (!state || state.owner!=owner || state.changing || state.dirty) return;
    NSUInteger request=++state.requests,generation=RVHomeGeneration(owner);
    // UIKit can end the pinch before the second finger lifts. Wait briefly
    // for the native pan to settle and discard the request if scrolling wins.
    CGFloat y=list.contentOffset.y;
    __block BOOL consumed=NO;
    for (NSNumber *ms in @[@45,@120,@245]) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,ms.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            if (consumed || state!=RVHomeGet(list) || request!=state.requests || state.changing || state.dirty ||
                generation!=RVHomeGeneration(owner)) return;
            if (fabs(y-list.contentOffset.y)>40) { consumed=YES;state.stage=@"scroll_won";return; }
            if (state.preview.finishing && state.preview.fraction<1 && ms.intValue<245) return;
            if ((list.tracking || list.dragging || RVHomeUpdating(list)) && ms.intValue<245) return;
            consumed=YES;
            @try { RVHomeCommit(state,columns,point); }
            @catch (NSException *ex) { RVHomeRestore(state,@"transition_unavailable"); }
        });
    }
}
static void RVHomeAttach(id owner,BOOL changed) {
    if (!NSThread.isMainThread || !RVHomeHooksReady || ![owner isKindOfClass:NSClassFromString(@"YTAppCollectionViewController")] ||
        ![(UIViewController *)owner viewIfLoaded].window) return;
    UICollectionView *list=RVObject(owner,"collectionView");
    RVHomeState *s=RVHomeGet(owner);
    if (s && (s.list!=list || s.layout!=list.collectionViewLayout || !RVHomeSurface(owner))) {
        RVHomeRestore(s,@"owner_changed");
        for (id object in @[owner,s.list ?: NSNull.null,s.layout ?: NSNull.null])
            if (RVHomeGet(object)==s) objc_setAssociatedObject(object,&RVHomeKey,nil,OBJC_ASSOCIATION_RETAIN);
        s=nil;
    }
    if (!s) {
        if (!RVHomeEligible(owner,list)) return;
        s=[RVHomeState new];s.owner=owner;s.list=list;s.layout=list.collectionViewLayout;s.stage=@"home_pinch_ready";
        s.known=[NSMapTable mapTableWithKeyOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality
                                     valueOptions:NSPointerFunctionsStrongMemory];
        for (id object in @[owner,list,s.layout]) objc_setAssociatedObject(object,&RVHomeKey,s,OBJC_ASSOCIATION_RETAIN);
        RVHomeAttachPinch(owner,list);
    }
    if (changed && s.seenGeneration!=RVHomeGeneration(owner)) {
        [s.seenLayouts removeAllObjects];
        if (s.preview) RVHomeEndPreview(s,NO);
    }
    if (s.measure && (changed || s.generation!=RVHomeGeneration(owner) || fabs(RVHomeWidth(list)-s.measure.width)>.5)) {
        s.dirty=YES;RVHomeQueueSync(s);
    }
}
static void RVInstallHomeColumns(void) {
    BOOL ready=RVHomeInstallLayout();
    // Install after the existing placeholder hook and keep its original
    // answer for every non-video. Texture may read the snapshot off-main.
    ready &= RVHook(@"YTCollectionViewController",@"collectionNode:constrainedSizeForItemAtIndexPath:",
                    @"{?={CGSize=dd}{CGSize=dd}}@:@@",NO,^id(IMP original,SEL sel) {
        return ^RVAdSizeRange(id owner,id node,NSIndexPath *path) {
            RVAdSizeRange range=((RVAdSizeRange(*)(id,SEL,id,id))original)(owner,sel,node,path);
            RVHomeMeasure *m=RVHomeGet(owner).measure;
            if (m && path && [m.roles[path] integerValue]==HCVideo) {
                CGFloat width=hcWidth(m.width,m.columns);
                if (width>0) range.min.width=range.max.width=width;
            }
            return range;
        };
    });
    NSString *cls=@"YTInnerTubeCollectionViewController";
    for (NSString *event in @[@"viewDidAppear:",@"didCompletePerformBatchUpdates:"])
        ready &= RVHook(cls,event,@"v@:B",NO,^id(IMP original,SEL sel) {
            return ^(id owner,BOOL flag) {
                ((void(*)(id,SEL,BOOL))original)(owner,sel,flag);
                RVHomeAttach(owner,YES);
            };
        });
    ready &= RVHook(cls,@"viewDidLayoutSubviews",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(id owner) {
            ((void(*)(id,SEL))original)(owner,sel);
            RVHomeAttach(owner,NO);
        };
    });
    RVHomeHooksReady=ready;
    if (ready) { RVHomeInstallCardLayout();RVHomeInstallInline(); }
}
