// SPDX-License-Identifier: MIT
// Limit sizing to inline player hosts in classified, compact Home videos.
// The player itself can move to Watch. Never leave a transform on it.
static char RVHomeCanvasKey;
@interface RVHomeCanvas : NSObject
@property(nonatomic,weak) UIView *playable;
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic) BOOL clipped;
@property(nonatomic) CGAffineTransform applied;
@end
@implementation RVHomeCanvas @end

static void RVHomeResetInline(UIView *node) {
    RVHomeCanvas *record=objc_getAssociatedObject(node,&RVHomeCanvasKey);
    if (!record) return;
    objc_setAssociatedObject(node,&RVHomeCanvasKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    UIView *host=record.playable;
    if (!host || !CGAffineTransformEqualToTransform(host.transform,record.applied)) return;
    host.transform=CGAffineTransformIdentity;host.clipsToBounds=record.clipped;
    if (host.superview==node) {
        host.frame=node.bounds;
        [node setNeedsLayout];
    }
}
static UIView *RVHomeInlinePlayer(UIView *watch) {
    if (![watch isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackWatchView")]) return nil;
    UIView *player=RVObject(watch,"playerView");
    return [player isKindOfClass:UIView.class] && player.superview==watch ? player : nil;
}
static void RVHomeFillInline(UIView *child,UIView *parent) {
    if (!child || child.superview!=parent || !CGAffineTransformIsIdentity(child.transform)) return;
    if (!CGRectEqualToRect(child.frame,parent.bounds)) child.frame=parent.bounds;
}
static void RVHomeFitInline(UIView *node) {
    RVHomeCanvas *record=objc_getAssociatedObject(node,&RVHomeCanvasKey);
    if (!node.window) { RVHomeResetInline(node);return; }
    UIView *ancestor=node.superview;
    while (ancestor && ![ancestor isKindOfClass:UICollectionViewCell.class]) ancestor=ancestor.superview;
    UICollectionViewCell *cell=(UICollectionViewCell *)ancestor;
    ancestor=cell.superview;
    while (ancestor && ![ancestor isKindOfClass:UICollectionView.class]) ancestor=ancestor.superview;
    UICollectionView *list=(UICollectionView *)ancestor;
    RVHomeState *s=RVHomeGet(list);
    if (!s || s.list!=list || !cell) { RVHomeResetInline(node);return; }
    if (!s.inlineNodes) s.inlineNodes=[NSHashTable weakObjectsHashTable];
    [s.inlineNodes addObject:node];
    if (s.busy || s.dirty || s.preview) return;
    NSIndexPath *path=[list indexPathForCell:cell];
    CGFloat w=cell.bounds.size.width;
    if (!path || s.measure.columns<2 || [s.measure.roles[path] integerValue]!=HCVideo ||
        fabs(w-hcWidth(s.measure.width,s.measure.columns))>1.1 || cell.bounds.size.height<w*.5625) {
        RVHomeResetInline(node);return;
    }
    UIView *host=RVObject(node,"playableView");
    if (record && (record.playable!=host || record.cell!=cell)) { RVHomeResetInline(node);record=nil; }
    if (![host isKindOfClass:UIView.class] || host.superview!=node || host==node) return;
    if (!CGAffineTransformIsIdentity(host.transform) &&
        (!record || !CGAffineTransformEqualToTransform(host.transform,record.applied))) return;
    CGRect media=CGRectMake(0,0,w,w*.5625);
    CGRect target=[node convertRect:media fromView:cell];
    HCCanvas fit;
    if (!hcCanvas(target.size.width,target.size.height,&fit) ||
        !isfinite(target.origin.x) || !isfinite(target.origin.y)) return;
    if (!record) {
        record=[RVHomeCanvas new];record.cell=cell;record.playable=host;
        record.clipped=host.clipsToBounds;
        objc_setAssociatedObject(node,&RVHomeCanvasKey,record,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    record.applied=CGAffineTransformMakeScale(fit.scale,fit.scale);
    CGRect bounds=CGRectMake(0,0,fit.width,fit.height);
    CGPoint anchor=host.layer.anchorPoint;
    CGPoint center=CGPointMake(target.origin.x+anchor.x*target.size.width,
                               target.origin.y+anchor.y*target.size.height);
    if (!CGAffineTransformEqualToTransform(host.transform,record.applied) ||
        !CGRectEqualToRect(host.bounds,bounds) || !CGPointEqualToPoint(host.layer.position,center)) {
        host.bounds=bounds;host.layer.position=center;host.transform=record.applied;s.inlineFits++;
    }
    host.clipsToBounds=YES;
    // Match the node's native layout chain. Do not touch a shared player
    // that has already been detached or transferred to a different owner.
    for (UIView *watch in host.subviews) {
        if (![watch isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackWatchView")]) continue;
        RVHomeFillInline(watch,host);
        RVHomeFillInline(RVHomeInlinePlayer(watch),watch);
    }
    RVHomeFillInline(RVHomeInlinePlayer(host),host);
}
static void RVHomeInlineLayout(UIView *node) {
    if (!NSThread.isMainThread) return;
    [CATransaction begin];[CATransaction setDisableActions:YES];
    @try { RVHomeFitInline(node); }
    @catch (NSException *exception) { RVHomeResetInline(node); }
    @finally { [CATransaction commit]; }
}
static NSArray *RVHomeInlineReport(RVHomeState *s) {
    NSMutableArray *rows=[NSMutableArray array];
    for (UIView *node in s.inlineNodes.allObjects) {
        if (!node.window || rows.count>=8) continue;
        RVHomeCanvas *record=objc_getAssociatedObject(node,&RVHomeCanvasKey);
        UIView *host=record.playable;
        UICollectionViewCell *cell=record.cell;
        if (!host || !cell || ![node isDescendantOfView:cell]) continue;
        UIView *player=RVHomeInlinePlayer(host);
        for (UIView *watch in host.subviews) if (!player) player=RVHomeInlinePlayer(watch);
        if (!player && !RVBool(node,"isPlayingInline")) continue;
        UIView *render=RVObject(player,"renderingView");
        if (![render isKindOfClass:UIView.class] || ![render isDescendantOfView:player]) render=nil;
        NSMutableDictionary *row=[NSMutableDictionary dictionary];
        row[@"card_width"]=@(cell.bounds.size.width);
        row[@"scale"]=@(host.transform.a);
        for (UIView *view in @[node,host,player ?: host,render ?: host]) {
            CGRect f=[cell convertRect:view.bounds fromView:view];
            if (!isfinite(f.origin.x+f.origin.y+f.size.width+f.size.height)) continue;
            NSString *key=view==node ? @"node" : view==host ? @"host" : view==player ? @"player" : @"render";
            row[key]=@[@(f.origin.x),@(f.origin.y),@(f.size.width),@(f.size.height)];
        }
        [rows addObject:row];
    }
    return rows;
}
static void RVHomeInstallInline(void) {
    NSString *cls=@"YTInlinePlaybackPlayerNodeView";
    for (NSString *method in @[@"layoutSubviews",@"didMoveToWindow",@"didStartPlayback"]) {
        RVHook(cls,method,@"v@:",NO,^id(IMP original,SEL sel) {
            return ^(UIView *node) {
                ((void(*)(id,SEL))original)(node,sel);
                RVHomeInlineLayout(node);
            };
        });
    }
    RVHook(cls,@"setPlayableView:",@"v@:@",NO,^id(IMP original,SEL sel) {
        return ^(UIView *node,UIView *view) {
            RVHomeResetInline(node);
            ((void(*)(id,SEL,id))original)(node,sel,view);
            RVHomeInlineLayout(node);
        };
    });
}
