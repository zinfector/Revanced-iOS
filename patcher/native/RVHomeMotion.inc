// SPDX-License-Identifier: MIT
// A transient viewport cover bridges the asynchronous Texture measurement.
// The live cells animate on their presentation layers. Never write temporary
// frames to the data source or the collection layout.
@interface RVHomeMotion : NSObject
@property(nonatomic,strong) UIView *cover;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,NSValue *> *origins;
@property(nonatomic) CGPoint focus;
@property(nonatomic) CGSize size;
@property(nonatomic) int oldColumns;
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
    motion.oldColumns=RVHomeColumns(list);motion.size=list.bounds.size;
    motion.focus=CGPointMake(point.x-list.bounds.origin.x,point.y-list.bounds.origin.y);
    NSMutableDictionary *frames=[NSMutableDictionary dictionary];
    for (NSIndexPath *path in list.indexPathsForVisibleItems) {
        CGRect f=RVHomeViewportFrame(list,path);
        if (f.size.height>=24) frames[path]=[NSValue valueWithCGRect:f];
    }
    RVHomePreview *preview=state.preview;
    if (preview) {
        const HCFrame *from=preview.from.bytes,*to=preview.to.bytes;
        for (NSUInteger i=0;i<preview.paths.count;i++) {
            if (!frames[preview.paths[i]]) continue;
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
    if (!reduce) for (NSIndexPath *path in list.indexPathsForVisibleItems) {
        UICollectionViewCell *cell=[list cellForItemAtIndexPath:path];
        CGRect f=RVHomeViewportFrame(list,path);
        if (!cell || f.size.height<24 || f.size.width<1) continue;
        NSValue *old=motion.origins[path];
        CGPoint center=CGPointMake(CGRectGetMidX(f),CGRectGetMidY(f));
        CGFloat dx=0,dy=0,scale=1;
        if (old) {
            CGRect from=old.CGRectValue;
            dx=CGRectGetMidX(from)-center.x;dy=CGRectGetMidY(from)-center.y;
            scale=MAX(.32,MIN(3.3,from.size.width/f.size.width));
        } else {
            dx=(motion.focus.x-center.x)*.28;dy=(motion.focus.y-center.y)*.28;
            scale=motion.oldColumns<RVHomeColumns(list) ? .76 : 1.14;
        }
        CABasicAnimation *position=[CABasicAnimation animationWithKeyPath:@"position"];
        position.additive=YES;position.fromValue=[NSValue valueWithCGPoint:CGPointMake(dx,dy)];
        position.toValue=[NSValue valueWithCGPoint:CGPointZero];
        CABasicAnimation *zoom=[CABasicAnimation animationWithKeyPath:@"transform"];
        CGFloat vertical=old ? MAX(.32,MIN(3.3,old.CGRectValue.size.height/f.size.height)) : scale;
        zoom.fromValue=[NSValue valueWithCATransform3D:CATransform3DMakeScale(scale,vertical,1)];
        zoom.toValue=[NSValue valueWithCATransform3D:CATransform3DIdentity];
        CABasicAnimation *fade=[CABasicAnimation animationWithKeyPath:@"opacity"];
        fade.fromValue=old ? @.82 : @0;fade.toValue=@(cell.layer.opacity);
        CAAnimationGroup *group=[CAAnimationGroup animation];
        group.duration=.32;group.timingFunction=[CAMediaTimingFunction functionWithControlPoints:.2 :.75 :.2 :1];
        position.duration=zoom.duration=.32;fade.duration=.2;
        group.animations=@[position,zoom,fade];
        [cell.layer addAnimation:group forKey:@"RVPort.Home.spread"];moved++;
    }
    s.animatedCards=moved;
    [UIView animateWithDuration:reduce ? .10 : .14 delay:0
        options:UIViewAnimationOptionAllowUserInteraction|UIViewAnimationOptionCurveEaseOut
        animations:^{ cover.alpha=0; } completion:^(BOOL finished){ [cover removeFromSuperview]; }];
}
