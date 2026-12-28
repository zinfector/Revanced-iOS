// SPDX-License-Identifier: MIT
// Only the Home Elements container owns these corrections. Never resize
// the watch, player or rendering surface from a playback layout callback.
static char RVHomeCanvasKey,RVHomeCanvasPending;
@interface RVHomeCanvas : NSObject
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic) CATransform3D applied;
@property(nonatomic,weak) UIView *controls;
@property(nonatomic) CGFloat controlScale;
@property(nonatomic) CGSize controlSize;
@property(nonatomic) NSUInteger controlSerial;
@end
@implementation RVHomeCanvas @end
static BOOL RVHomeWatchHost(UIView *view) {
    return [view isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackWatchView")];
}
static UIView *RVHomeInlinePlayer(UIView *watch) {
    UIView *player=RVObject(watch,"playerView");
    return [player isKindOfClass:UIView.class] && player.superview==watch ? player : nil;
}
static UIView *RVHomeInlineControls(UIView *player) {
    Class cls=NSClassFromString(@"YTInlineMutedPlaybackPlayerOverlayView");
    for (UIView *v in player.subviews) if ([v isKindOfClass:cls]) return v;
    return nil;
}
static void RVHomeRestoreControls(RVHomeCanvas *record) {
    UIView *v=record.controls;
    if (!v) return;
    record.controls=nil;
    CGFloat scale=record.controlScale;
    if (!CGAffineTransformEqualToTransform(v.transform,CGAffineTransformMakeScale(scale,scale))) return;
    CGRect b=v.bounds;
    b.size=v.superview ? v.superview.bounds.size : record.controlSize;
    [UIView performWithoutAnimation:^{
        v.transform=CGAffineTransformIdentity;
        v.bounds=b;
    }];
}
static void RVHomeFitControls(RVHomeCanvas *record,UIView *player,RVHomeState *s) {
    if (s.changing) return;
    UIView *v=RVHomeInlineControls(player);
    if (record.controls!=v) RVHomeRestoreControls(record);
    if (!v || !v.window) return;
    CGSize size=player.bounds.size;
    CGFloat scale=hcInlineControlScale(RVHomeColumns(s.list),size.width,size.height);
    if (scale>=1) { RVHomeRestoreControls(record);return; }
    // One write per overlay and committed player size. Never chase
    // mutations made by the player in response to a bounds change.
    if (record.controls==v && record.controlSerial==s.serial &&
        CGSizeEqualToSize(size,record.controlSize)) return;
    if (!CGAffineTransformIsIdentity(v.transform) &&
        (record.controls!=v || !CGAffineTransformEqualToTransform(v.transform,
            CGAffineTransformMakeScale(record.controlScale,record.controlScale)))) return;
    CGRect b=v.bounds;
    b.size=CGSizeMake(size.width/scale,size.height/scale);
    record.controls=v;record.controlScale=scale;record.controlSize=size;record.controlSerial=s.serial;
    // The native overlay lays out its own labels, tap targets and slider
    // in the larger bounds. UIKit maps their touches through the same scale.
    [UIView performWithoutAnimation:^{
        v.transform=CGAffineTransformMakeScale(scale,scale);
        v.bounds=b;
    }];
}
static void RVHomeResetInline(UIView *host) {
    RVHomeCanvas *record=objc_getAssociatedObject(host,&RVHomeCanvasKey);
    if (!record) return;
    objc_setAssociatedObject(host,&RVHomeCanvasKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    RVHomeRestoreControls(record);
    if (!CATransform3DIsIdentity(record.applied) &&
        CATransform3DEqualToTransform(host.layer.sublayerTransform,record.applied)) {
        [CATransaction begin];[CATransaction setDisableActions:YES];
        host.layer.sublayerTransform=CATransform3DIdentity;
        [CATransaction commit];
    }
}
// After returning to one column the compact measure is gone, but an
// Elements player may still have the previous grid's dimensions.
static BOOL RVHomeMediaPath(RVHomeState *s,NSIndexPath *path) {
    if (!path) return NO;
    if (s.measure) return [s.measure.roles[path] integerValue]==HCVideo;
    if (!s.requests || path.item || !s.owner) return NO;
    NSArray *sections=RVObject(s.owner,"sectionControllers");
    if (![sections isKindOfClass:NSArray.class] || (NSUInteger)path.section>=sections.count ||
        path.section>=s.list.numberOfSections || [s.list numberOfItemsInSection:path.section]!=1) return NO;
    id entry=RVHomeEntry(sections[path.section],0);
    if (!entry) return NO;
    NSNumber *known=[s.known objectForKey:entry];
    if (!known) { known=@(RVHomeRoleForEntry(entry));[s.known setObject:known forKey:entry]; }
    return known.integerValue==HCVideo;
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
    if (!RVHomeMediaPath(s,path) || fabs(w-hcWidth(RVHomeWidth(s.list),RVHomeColumns(s.list)))>1.1 ||
        cell.bounds.size.height<w*.5625) {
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
    RVHomeFitControls(record,player,s);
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
// Repair a stale Elements rectangle at most once per cell and committed
// size. Never write the watch or player's frame in their layout callbacks.
static char RVHomeBoxKey;
@interface RVHomeInlineBox : NSObject
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic) BOOL pending,adjusted;
@property(nonatomic) CGFloat width;
@property(nonatomic) NSUInteger serial;
@end
@implementation RVHomeInlineBox @end
static void RVHomeFitBox(UIView *box,RVHomeInlineBox *record) {
    if (!box.window || !box.superview || !CGAffineTransformIsIdentity(box.transform)) return;
    UICollectionViewCell *cell=nil;
    RVHomeState *s=nil;
    for (UIView *v=box.superview;v;v=v.superview) {
        if ([v isKindOfClass:UICollectionViewCell.class]) cell=(UICollectionViewCell *)v;
        if (cell && [v isKindOfClass:UICollectionView.class] && RVHomeGet(v).list==v) {
            s=RVHomeGet(v);break;
        }
    }
    if (!s || !cell) return;
    if (!s.inlineBoxes) s.inlineBoxes=[NSHashTable weakObjectsHashTable];
    if (![s.inlineBoxes containsObject:box]) [s.inlineBoxes addObject:box];
    if (s.busy || s.dirty || s.preview || s.changing) return;
    NSIndexPath *path=[s.list indexPathForCell:cell];
    CGFloat w=cell.bounds.size.width;
    if (!RVHomeMediaPath(s,path) || fabs(w-hcWidth(RVHomeWidth(s.list),RVHomeColumns(s.list)))>1.1 ||
        w<111 || cell.bounds.size.height<w*.5625) return;
    if (record.serial!=s.serial || record.cell!=cell || fabs(w-record.width)>.5) {
        record.adjusted=NO;record.serial=s.serial;record.cell=cell;record.width=w;
    }
    CGRect target=[box.superview convertRect:CGRectMake(0,0,w,w*.5625) fromView:cell];
    CGRect actual=box.frame;
    if (!record.adjusted && hcBoxNeedsFit((HCFrame){actual.origin.x,actual.origin.y,actual.size.width,actual.size.height},
                                         (HCFrame){target.origin.x,target.origin.y,target.size.width,target.size.height})) {
        record.adjusted=YES;
        [UIView performWithoutAnimation:^{ box.frame=target; }];
        s.inlineBoxFits++;
    }
    for (UIView *watch in box.subviews) if (RVHomeWatchHost(watch)) RVHomeQueueInline(watch);
}
static void RVHomeQueueBox(UIView *box) {
    if (!box.window || !NSThread.isMainThread) return;
    RVHomeInlineBox *record=objc_getAssociatedObject(box,&RVHomeBoxKey);
    if (!record) {
        record=[RVHomeInlineBox new];
        objc_setAssociatedObject(box,&RVHomeBoxKey,record,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (record.pending) return;
    record.pending=YES;
    __weak UIView *weak=box;
    dispatch_async(dispatch_get_main_queue(),^{
        @try { RVHomeFitBox(weak,record); }
        @finally { record.pending=NO; }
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
        UIView *overlay=RVHomeInlineControls(player),*audio=nil;
        for (UIView *v in overlay.subviews)
            if ([v isKindOfClass:NSClassFromString(@"YTInlineMutedPlaybackAudioIconView")]) audio=v;
        if (overlay) row[@"overlay_logical_width"]=@(overlay.bounds.size.width);
        UIView *views[]={host.superview,host,player,render,overlay,audio,
                         RVObject(overlay,"captionOverlayView"),RVObject(overlay,"scrubberView")};
        NSArray *keys=@[@"node",@"host",@"player",@"render",@"overlay",@"audio",@"caption",@"scrubber"];
        for (NSUInteger i=0;i<keys.count;i++) if ([views[i] isKindOfClass:UIView.class] && [views[i] isDescendantOfView:cell]) {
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
        if (!RVHomeMediaPath(s,path)) continue;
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
    NSString *overlay=@"YTInlineMutedPlaybackPlayerOverlayView";
    RVHook(overlay,@"didMoveToWindow",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(UIView *v) {
            ((void(*)(id,SEL))original)(v,sel);
            UIView *watch=v.superview.superview;
            if (RVHomeWatchHost(watch)) RVHomeQueueInline(watch);
        };
    });
    RVHook(overlay,@"willMoveToSuperview:",@"v@:@",NO,^id(IMP original,SEL sel) {
        return ^(UIView *v,UIView *next) {
            UIView *watch=v.superview.superview;
            if (watch && v.superview!=next) {
                RVHomeCanvas *record=objc_getAssociatedObject(watch,&RVHomeCanvasKey);
                if (record.controls==v) RVHomeRestoreControls(record);
            }
            ((void(*)(id,SEL,id))original)(v,sel,next);
        };
    });
    NSString *cls=@"YTElementsInlineMutedPlaybackView";
    for (NSString *method in @[@"layoutSubviews",@"didMoveToWindow"]) {
        RVHook(cls,method,@"v@:",NO,^id(IMP original,SEL sel) {
            return ^(UIView *parent) {
                ((void(*)(id,SEL))original)(parent,sel);
                RVHomeQueueBox(parent);
            };
        });
    }
    RVHook(cls,@"setPlayerViewContainer:",@"v@:@",NO,^id(IMP original,SEL sel) {
        return ^(UIView *parent,UIView *next) {
            for (UIView *watch in parent.subviews) if (RVHomeWatchHost(watch)) RVHomeResetInline(watch);
            ((void(*)(id,SEL,id))original)(parent,sel,next);
            RVHomeQueueBox(parent);
            if (RVHomeWatchHost(next)) RVHomeQueueInline(next);
        };
    });
    for (NSString *method in @[@"setPlayerView:",@"restoreActivePlayerView:"]) {
        RVHook(@"YTInlineMutedPlaybackWatchView",method,@"v@:@",NO,^id(IMP original,SEL sel) {
            return ^(UIView *watch,UIView *player) {
                RVHomeResetInline(watch);
                ((void(*)(id,SEL,id))original)(watch,sel,player);
                if (player) {
                    if ([watch.superview isKindOfClass:NSClassFromString(@"YTElementsInlineMutedPlaybackView")])
                        RVHomeQueueBox(watch.superview);
                    RVHomeQueueInline(watch);
                }
            };
        });
    }
}
