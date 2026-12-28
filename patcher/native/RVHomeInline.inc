// SPDX-License-Identifier: MIT
// Only the Home Elements container owns this correction. Never change
// UIView frames, bounds, transforms or layout invalidation from playback.
static char RVHomeCanvasKey,RVHomeCanvasPending;
@interface RVHomeCanvas : NSObject
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic) CATransform3D applied;
@end
@implementation RVHomeCanvas @end
static BOOL RVHomeWatchHost(UIView *view) {
    return [view isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackWatchView")];
}
static UIView *RVHomeInlinePlayer(UIView *watch) {
    UIView *player=RVObject(watch,"playerView");
    return [player isKindOfClass:UIView.class] && player.superview==watch ? player : nil;
}
static void RVHomeResetInline(UIView *host) {
    RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
    if (!record) return;
    objc_setAssociatedObject(host,&RVHomeCanvasKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (!CATransform3DIsIdentity(record.applied) &&
        CATransform3DEqualToTransform(host.layer.sublayerTransform,record.applied)) {
        [CATransaction begin];[CATransaction setDisableActions:YES];
        host.layer.sublayerTransform=CATransform3DIdentity;
        [CATransaction commit];
    }
}
static void RVHomeFitInline(UIView *host) {
    RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
    UIView *player=RVHomeInlinePlayer(host);
    if (!host.window || !player || !RVHomeWatchHost(host) ||
        ![host.superview isKindOfClass:NSClassFromString(@"YTElementsInlineMutedPlaybackView")]) {
        RVHomeResetInline(host);return;
    }
    UICollectionViewCell *cell=nil;
    RVHomeState *s=nil;
    for (UIView *v=host.superview;v;v=v.superview) {
        if ([v isKindOfClass:UICollectionViewCell.class]) cell=(UICollectionViewCell *)v;
        if (cell && [v isKindOfClass:UICollectionView.class]) {
            s=RVHomeGet(v);
            if (s && s.list==v) break;
            s=nil;
        }
    }
    if (!s || !cell) { RVHomeResetInline(host);return; }
    if (!s.inlineNodes) s.inlineNodes=[NSHashTable weakObjectsHashTable];
    if (![s.inlineNodes containsObject:host]) [s.inlineNodes addObject:host];
    if (s.busy || s.dirty || s.preview) return;
    NSIndexPath *path=[s.list indexPathForCell:cell];
    CGFloat w=cell.bounds.size.width;
    if (!path || s.measure.columns<2 || [s.measure.roles[path] integerValue]!=HCVideo ||
        fabs(w-hcWidth(s.measure.width,s.measure.columns))>1.1 || cell.bounds.size.height<w*.5625) {
        RVHomeResetInline(host);return;
    }
    CATransform3D now=host.layer.sublayerTransform;
    if (!CATransform3DIsIdentity(now) && (!record || !CATransform3DEqualToTransform(now,record.applied))) return;
    // The player's own layer.frame excludes the parent sublayerTransform.
    // Convert only as far as the watch, so neither input contains our output.
    CGRect src=player.layer.frame;
    CGRect target=[host convertRect:CGRectMake(0,0,w,w*.5625) fromView:cell];
    CGPoint anchor=host.layer.anchorPoint;
    CGRect bounds=host.bounds;
    HCInlineFit fit;
    if (!hcInlineFit((HCFrame){src.origin.x,src.origin.y,src.size.width,src.size.height},
        (HCFrame){target.origin.x,target.origin.y,target.size.width,target.size.height},
        bounds.origin.x+anchor.x*bounds.size.width,bounds.origin.y+anchor.y*bounds.size.height,&fit)) return;
    if (!record) {
        record=[RVHomeCanvas new];
        objc_setAssociatedObject(host,&RVHomeCanvasKey,record,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    CATransform3D t=CATransform3DMakeScale(fit.scale,fit.scale,1);
    t.m41=fit.dx;t.m42=fit.dy;
    record.cell=cell;record.applied=t;
    if (CATransform3DEqualToTransform(now,t)) return;
    [CATransaction begin];[CATransaction setDisableActions:YES];
    host.layer.sublayerTransform=t;
    [CATransaction commit];s.inlineFits++;
}
static void RVHomeQueueInline(UIView *host) {
    if (!host || !host.window || objc_getAssociatedObject(host,&RVHomeCanvasPending)) return;
    objc_setAssociatedObject(host,&RVHomeCanvasPending,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UIView *weak=host;
    dispatch_async(dispatch_get_main_queue(),^{
        UIView *watch=weak;
        if (!watch) return;
        @try { RVHomeFitInline(watch); }
        @catch (NSException *ex) { RVHomeResetInline(watch); }
        @finally { objc_setAssociatedObject(watch,&RVHomeCanvasPending,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
    });
}
static NSArray *RVHomeInlineReport(RVHomeState *s) {
    NSMutableArray *rows=[NSMutableArray array];
    for (UIView *host in s.inlineNodes.allObjects) {
        if (!host.window || rows.count>=8) continue;
        RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
        UICollectionViewCell *cell=record.cell;
        if (!cell || ![host isDescendantOfView:cell]) continue;
        UIView *player=RVHomeInlinePlayer(host);
        UIView *render=RVObject(player,"renderingView");
        if (![render isKindOfClass:UIView.class] || ![render isDescendantOfView:player]) render=nil;
        NSMutableDictionary *row=[NSMutableDictionary dictionary];
        row[@"card_width"]=@(cell.bounds.size.width);
        row[@"scale"]=@(host.layer.sublayerTransform.m11);
        row[@"class"]=NSStringFromClass(host.class);
        UIView *views[]={host.superview,host,player,render};
        NSArray *keys=@[@"node",@"host",@"player",@"render"];
        for (int i=0;i<4;i++) if (views[i]) {
            CGRect f=[cell convertRect:views[i].bounds fromView:views[i]];
            if (!isfinite(f.origin.x+f.origin.y+f.size.width+f.size.height)) continue;
            row[keys[i]]=@[@(f.origin.x),@(f.origin.y),@(f.size.width),@(f.size.height)];
        }
        [rows addObject:row];
    }
    return rows;
}
static NSArray *RVHomeInlineTree(RVHomeState *s) {
    // Read only class names and geometry on an explicit USB request.
    NSMutableArray *rows=[NSMutableArray array];
    for (UICollectionViewCell *cell in s.list.visibleCells) {
        NSIndexPath *path=[s.list indexPathForCell:cell];
        if (!path || [s.measure.roles[path] integerValue]!=HCVideo) continue;
        NSMutableArray<UIView *> *queue=[NSMutableArray arrayWithObject:cell];
        for (NSUInteger i=0;i<queue.count && rows.count<24;i++) {
            UIView *v=queue[i];NSString *name=NSStringFromClass(v.class);
            if (v.hidden || v.alpha<.05) continue;
            if ([name containsString:@"Player"] || [name containsString:@"Playback"] ||
                [name containsString:@"Rendering"] || [name containsString:@"VideoView"]) {
                CGRect f=[cell convertRect:v.bounds fromView:v];
                [rows addObject:@[name,NSStringFromClass(v.superview.class) ?: @"",
                     @(f.origin.x),@(f.origin.y),@(f.size.width),@(f.size.height)]];
            }
            for (UIView *child in v.subviews) if (queue.count<250) [queue addObject:child];
        }
    }
    return rows;
}
static void RVHomeInstallInline(void) {
    NSString *cls=@"YTElementsInlineMutedPlaybackView";
    RVHook(cls,@"layoutSubviews",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(UIView *parent) {
            ((void(*)(id,SEL))original)(parent,sel);
            for (UIView *watch in parent.subviews) if (RVHomeWatchHost(watch)) RVHomeQueueInline(watch);
        };
    });
    RVHook(cls,@"setPlayerViewContainer:",@"v@:@",NO,^id(IMP original,SEL sel) {
        return ^(UIView *parent,UIView *next) {
            for (UIView *watch in parent.subviews) if (RVHomeWatchHost(watch)) RVHomeResetInline(watch);
            ((void(*)(id,SEL,id))original)(parent,sel,next);
            if (RVHomeWatchHost(next)) RVHomeQueueInline(next);
        };
    });
    for (NSString *method in @[@"setPlayerView:",@"restoreActivePlayerView:"]) {
        RVHook(@"YTInlineMutedPlaybackWatchView",method,@"v@:@",NO,^id(IMP original,SEL sel) {
            return ^(UIView *watch,UIView *player) {
                RVHomeResetInline(watch);
                ((void(*)(id,SEL,id))original)(watch,sel,player);
                if (player) RVHomeQueueInline(watch);
            };
        });
    }
}
