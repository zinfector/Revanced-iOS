// SPDX-License-Identifier: MIT
// The active WatchView can be reparented independently of the Elements
// player node. Follow the live view hierarchy to a classified Home cell.
static char RVHomeCanvasKey;
@interface RVHomeCanvas : NSObject
@property(nonatomic,weak) UIView *parent;
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic) BOOL clipped;
@property(nonatomic) CGRect original;
@property(nonatomic) CGAffineTransform applied;
@end
@implementation RVHomeCanvas @end

static BOOL RVHomeWatchHost(UIView *view) {
    return [view isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackWatchView")];
}
static BOOL RVHomePlayerHost(UIView *view) {
    return [view isKindOfClass:NSClassFromString(@"YTPlayerView")];
}
static void RVHomeResetInline(UIView *host) {
    RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
    if (!record) return;
    objc_setAssociatedObject(host,&RVHomeCanvasKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (!CGAffineTransformEqualToTransform(host.transform,record.applied)) return;
    host.transform=CGAffineTransformIdentity;host.clipsToBounds=record.clipped;
    if (host.superview && host.superview==record.parent) {
        host.frame=record.original;
        [host.superview setNeedsLayout];
    }
    [host setNeedsLayout];
}
static UIView *RVHomeInlinePlayer(UIView *host) {
    if (RVHomePlayerHost(host)) return host;
    if (!RVHomeWatchHost(host)) return nil;
    UIView *player=RVObject(host,"playerView");
    if ([player isKindOfClass:UIView.class] && player.superview==host) return player;
    for (UIView *view in host.subviews) if (RVHomePlayerHost(view)) return view;
    return nil;
}
static UIView *RVHomePlaybackRoot(UIView *player) {
    for (UIView *v=player.superview;v && ![v isKindOfClass:UICollectionViewCell.class];v=v.superview)
        if (RVHomeWatchHost(v)) return v;
    return player;
}
static void RVHomeFitInline(UIView *host) {
    RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
    if (!host.window || !host.superview || (RVHomePlayerHost(host) && RVHomePlaybackRoot(host)!=host)) {
        RVHomeResetInline(host);return;
    }
    UICollectionViewCell *cell=nil;
    RVHomeState *s=nil;
    // An Elements host may include its own inner scroll or collection view.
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
    [s.inlineNodes addObject:host];
    if (s.busy || s.dirty || s.preview) return;
    NSIndexPath *path=[s.list indexPathForCell:cell];
    CGFloat w=cell.bounds.size.width;
    if (!path || s.measure.columns<2 || [s.measure.roles[path] integerValue]!=HCVideo ||
        fabs(w-hcWidth(s.measure.width,s.measure.columns))>1.1 || cell.bounds.size.height<w*.5625) {
        RVHomeResetInline(host);return;
    }
    if (record && (record.parent!=host.superview || record.cell!=cell)) {
        RVHomeResetInline(host);record=nil;
    }
    if (!CGAffineTransformIsIdentity(host.transform) &&
        (!record || !CGAffineTransformEqualToTransform(host.transform,record.applied))) return;
    CGRect target=[host.superview convertRect:CGRectMake(0,0,w,w*.5625) fromView:cell];
    HCCanvas fit;
    if (!hcCanvas(target.size.width,target.size.height,&fit) ||
        !isfinite(target.origin.x) || !isfinite(target.origin.y)) return;
    if (!record) {
        record=[RVHomeCanvas new];record.cell=cell;record.parent=host.superview;
        record.original=host.frame;record.clipped=host.clipsToBounds;
        objc_setAssociatedObject(host,&RVHomeCanvasKey,record,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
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
    UIView *player=RVHomeInlinePlayer(host);
    if (player && player!=host && player.superview==host && CGAffineTransformIsIdentity(player.transform) &&
        !CGRectEqualToRect(player.frame,host.bounds)) player.frame=host.bounds;
}
static void RVHomeInlineLayout(UIView *host) {
    if (!host || !NSThread.isMainThread) return;
    [CATransaction begin];[CATransaction setDisableActions:YES];
    @try { RVHomeFitInline(host); }
    @catch (NSException *exception) { RVHomeResetInline(host); }
    @finally { [CATransaction commit]; }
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
        row[@"scale"]=@(host.transform.a);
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
    for (NSString *cls in @[@"YTInlineMutedPlaybackWatchView",@"YTPlayerView"]) {
        for (NSString *method in @[@"layoutSubviews",@"didMoveToWindow"]) {
            RVHook(cls,method,@"v@:",NO,^id(IMP original,SEL sel) {
                return ^(UIView *view) {
                    ((void(*)(id,SEL))original)(view,sel);
                    UIView *root=RVHomePlayerHost(view) ? RVHomePlaybackRoot(view) : view;
                    RVHomeInlineLayout(root);
                };
            });
        }
        RVHook(cls,@"willMoveToSuperview:",@"v@:@",NO,^id(IMP original,SEL sel) {
            return ^(UIView *view,UIView *parent) {
                if (view.superview!=parent) RVHomeResetInline(view);
                ((void(*)(id,SEL,id))original)(view,sel,parent);
            };
        });
    }
    for (NSString *method in @[@"setPlayerView:",@"restoreActivePlayerView:"]) {
        RVHook(@"YTInlineMutedPlaybackWatchView",method,@"v@:@",NO,^id(IMP original,SEL sel) {
            return ^(UIView *watch,UIView *player) {
                ((void(*)(id,SEL,id))original)(watch,sel,player);
                RVHomeInlineLayout(watch);
            };
        });
    }
}
