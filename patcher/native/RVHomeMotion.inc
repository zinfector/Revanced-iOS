// SPDX-License-Identifier: MIT
// A transient viewport cover bridges the asynchronous Texture measurement.
// Only the current mounted cells participate in the handoff.
@interface RVHomeMotion : NSObject
@property(nonatomic,strong) UIView *cover;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,NSValue *> *origins;
@property(nonatomic) CGPoint focus;
@property(nonatomic) CGSize size;
@property(nonatomic) BOOL predicted;
@end
@implementation RVHomeMotion @end

static void RVHomeCancelMotion(RVHomeState *state) {
    [state.motion.cover removeFromSuperview];state.motion=nil;
}
static CGRect RVHomeViewportFrame(UICollectionView *list,NSIndexPath *path) {
    CGRect f=[list.collectionViewLayout layoutAttributesForItemAtIndexPath:path].frame;
    return CGRectOffset(f,-list.bounds.origin.x,-list.bounds.origin.y);
}
static void RVHomeBeginMotion(RVHomeState *state,CGPoint point) {
    RVHomeCancelMotion(state);
    UICollectionView *list=state.list;
    UIView *parent=list.superview;
    if (!parent || !list.window || CGRectIsEmpty(list.bounds)) return;
    RVHomeMotion *motion=[RVHomeMotion new];state.motion=motion;
    motion.size=list.bounds.size;
    motion.focus=CGPointMake(point.x-list.bounds.origin.x,point.y-list.bounds.origin.y);
    NSMutableDictionary *frames=[NSMutableDictionary dictionary];
    for (NSIndexPath *path in list.indexPathsForVisibleItems) {
        CGRect f=RVHomeViewportFrame(list,path);
        if (f.size.height>=24) frames[path]=[NSValue valueWithCGRect:f];
    }
    RVHomePreview *preview=state.preview;
    motion.predicted=preview!=nil;
    if (preview) {
        [frames removeAllObjects];
        const HCFrame *from=preview.from.bytes,*to=preview.to.bytes;
        for (NSUInteger i=0;i<preview.paths.count;i++) {
            UICollectionViewCell *cell=[list cellForItemAtIndexPath:preview.paths[i]];
            if (!cell || ![preview.cells containsObject:cell]) continue;
            HCFrame f=hcTween(from[i],to[i],preview.fraction);
            frames[preview.paths[i]]=[NSValue valueWithCGRect:CGRectMake(f.x-list.bounds.origin.x,
                f.y-list.bounds.origin.y,f.w,f.h)];
        }
    }
    motion.origins=frames;
    UIView *cover=[list snapshotViewAfterScreenUpdates:NO];
    RVHomeEndPreview(state,NO);
    if (cover) {
        cover.accessibilityElementsHidden=YES;cover.userInteractionEnabled=NO;
        cover.frame=[list convertRect:list.bounds toView:parent];
        [parent insertSubview:cover aboveSubview:list];motion.cover=cover;
    }
    // Never strand a cover when an owner disappears or a batch is cancelled.
    __weak RVHomeMotion *weak=motion;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,780*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        [weak.cover removeFromSuperview];
    });
}
static void RVHomeFinishMotion(RVHomeState *s) {
    RVHomeMotion *motion=s.motion;s.motion=nil;
    if (!motion) return;
    UICollectionView *list=s.list;
    UIView *cover=motion.cover;
    if (!list.window || list.tracking || list.dragging || !CGSizeEqualToSize(list.bounds.size,motion.size)) {
        [cover removeFromSuperview];return;
    }
    BOOL reduce=UIAccessibilityIsReduceMotionEnabled();
    NSUInteger moved=0;
    s.endpointError=0;s.endpointChecks=0;s.missingVideos=0;
    if (!reduce) for (NSIndexPath *path in list.indexPathsForVisibleItems) {
        UICollectionViewCell *cell=[list cellForItemAtIndexPath:path];
        CGRect f=RVHomeViewportFrame(list,path);
        if (!cell || f.size.height<24 || f.size.width<1) continue;
        NSValue *old=motion.origins[path];
        if (motion.predicted && [s.measure.roles[path] integerValue]==HCVideo) {
            if (!old) s.missingVideos++;
            else {
                CGRect estimate=old.CGRectValue;
                CGFloat error=hypot(estimate.origin.x-f.origin.x,estimate.origin.y-f.origin.y);
                s.endpointError=MAX(s.endpointError,error);s.endpointChecks++;
            }
        }
        CGPoint center=CGPointMake(CGRectGetMidX(f),CGRectGetMidY(f));
        CGFloat dx=0,dy=0;
        if (old) {
            CGRect from=old.CGRectValue;
            dx=CGRectGetMidX(from)-center.x;
            // Keep the thumbnail and its corner overlays registered even
            // when Texture resolves a different number of metadata lines.
            dy=CGRectGetMinY(from)-CGRectGetMinY(f);
        } else {
            dx=(motion.focus.x-center.x)*.28;dy=(motion.focus.y-center.y)*.28;
        }
        // A completed preview already presented these cells. Crossfading
        // them a second time produces a visible pulse on a matched endpoint.
        if (motion.predicted && old && fabs(dx)<1 && fabs(dy)<1) continue;
        CABasicAnimation *position=[CABasicAnimation animationWithKeyPath:@"position"];
        position.additive=YES;position.fromValue=[NSValue valueWithCGPoint:CGPointMake(dx,dy)];
        position.toValue=[NSValue valueWithCGPoint:CGPointZero];
        CABasicAnimation *fade=[CABasicAnimation animationWithKeyPath:@"opacity"];
        fade.fromValue=old ? @.82 : @0;fade.toValue=@(cell.layer.opacity);
        CAAnimationGroup *group=[CAAnimationGroup animation];
        group.duration=.32;group.timingFunction=[CAMediaTimingFunction functionWithControlPoints:.2 :.75 :.2 :1];
        position.duration=.32;fade.duration=.2;
        group.animations=@[position,fade];
        [cell.layer addAnimation:group forKey:@"RVPort.Home.spread"];moved++;
    }
    s.animatedCards=moved;
    [UIView animateWithDuration:reduce ? .10 : .14 delay:0
        options:UIViewAnimationOptionAllowUserInteraction|UIViewAnimationOptionCurveEaseOut
        animations:^{ cover.alpha=0; } completion:^(BOOL finished){ [cover removeFromSuperview]; }];
}
