// SPDX-License-Identifier: MIT
// Keep collection layout attributes intact. Temporarily drive the mounted
// layers during the gesture and restore them before native measurement.
@interface RVHomePreview : NSObject
@property(nonatomic,strong) NSIndexPath *anchor;
@property(nonatomic,copy) NSDictionary<NSIndexPath *,UICollectionViewLayoutAttributes *> *mounts;
@property(nonatomic) BOOL incomplete;
@property(nonatomic,strong) NSArray<NSIndexPath *> *paths;
@property(nonatomic,strong) NSData *from,*to,*roles;
@property(nonatomic) int destination;
@property(nonatomic) CGFloat fraction;
@property(nonatomic) NSUInteger generation;
@property(nonatomic,strong) NSHashTable<UICollectionViewCell *> *cells;
@property(nonatomic,weak) RVHomeState *owner;
@property(nonatomic,weak) CADisplayLink *returnLink;
@property(nonatomic) CFTimeInterval lastTick,elapsed;
@property(nonatomic) CGFloat initial,velocity,duration;
@property(nonatomic) CFTimeInterval lastMotion;
@property(nonatomic) BOOL finishing;
- (void)settleFrame:(CADisplayLink *)link;
@end

static void RVHomeStartFrames(CADisplayLink *link,UICollectionView *list) {
    if (@available(iOS 15.0,*)) {
        NSInteger hz=list.window.screen.maximumFramesPerSecond;
        if (hz>60) link.preferredFrameRateRange=CAFrameRateRangeMake(60,hz,hz);
    }
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

static void RVHomeEndPreview(RVHomeState *s,BOOL springBack) {
    RVHomePreview *preview=s.preview;
    if (!preview) return;
    [preview.returnLink invalidate];
    s.preview=nil;
    BOOL staged=s.mounts.count>0;s.mounts=nil;
    for (UICollectionViewCell *cell in preview.cells.allObjects) {
        CALayer *layer=cell.layer;
        CALayer *shown=layer.presentationLayer;
        CATransform3D start=shown ? shown.transform : layer.transform;
        RVHomeReleaseCaption(cell);
        if (!springBack || staged || !cell.window || UIAccessibilityIsReduceMotionEnabled()) continue;
        CABasicAnimation *back=[CABasicAnimation animationWithKeyPath:@"transform"];
        // The title becomes native again here. Only translate its return,
        // so cancellation never zooms or distorts the type.
        back.fromValue=[NSValue valueWithCATransform3D:CATransform3DMakeTranslation(start.m41,start.m42,0)];
        back.toValue=[NSValue valueWithCATransform3D:layer.transform];
        back.duration=.18;back.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
        [layer addAnimation:back forKey:@"RVPort.Home.return"];
    }
    if (staged && !s.busy) {
        [s.layout invalidateLayout];
        if (!s.changing && !s.dirty && s.list.window && !RVHomeUpdating(s.list))
            [s.list layoutIfNeeded];
    }
}
// Use allocated Texture nodes only. Fit a bounded window around the
// destination once and restore each original size constraint immediately.
static NSDictionary *RVHomeFitRows(RVHomeState *s,RVHomeMeasure *m,RVHomePlan *start,
                                    RVHomePlan *target,NSIndexPath *anchor) {
    id map=RVObject(RVObject(s.list,"dataController"),"visibleMap");
    if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@")) return nil;
    CGFloat width=hcWidth(m.width,m.columns);
    CGRect viewport=s.list.bounds;
    CGFloat delta=target.cells[anchor].frame.origin.y-start.cells[anchor].frame.origin.y;
    CGRect band=CGRectInset(CGRectOffset(viewport,0,delta),0,-viewport.size.height*.55);
    NSMutableDictionary *heights=[NSMutableDictionary dictionary];
    // This runs on the main thread. Leave time for the preview's first
    // frame and use projected heights for the rest of the viewport.
    CFTimeInterval deadline=CACurrentMediaTime()+.003;
    for (UICollectionViewLayoutAttributes *a in target.all) {
        if (heights.count>=24 || CACurrentMediaTime()>=deadline) break;
        if (a.representedElementCategory!=UICollectionElementCategoryCell ||
            [m.roles[a.indexPath] integerValue]!=HCVideo || !CGRectIntersectsRect(band,a.frame)) continue;
        @autoreleasepool {
            id node=RVCommentRow(map,a.indexPath);
            if (!RVCan(node,"constrainedSizeForCalculatedLayout",@"{?={CGSize=dd}{CGSize=dd}}@:") ||
                !RVCan(node,"layoutThatFits:",@"@@:{?={CGSize=dd}{CGSize=dd}}")) continue;
            RVAdSizeRange original=((RVAdSizeRange(*)(id,SEL))objc_msgSend)(node,
                sel_registerName("constrainedSizeForCalculatedLayout"));
            CGFloat old=start.cells[a.indexPath].frame.size.width;
            if (!isfinite(original.max.width) || fabs(original.max.width-old)>1.1 ||
                original.max.height<=width*.5625 || original.min.height>width*.5625) continue;
            RVAdSizeRange fit=original;
            fit.min.width=fit.max.width=width;
            SEL selector=sel_registerName("layoutThatFits:");
            @try {
                id layout=((id(*)(id,SEL,RVAdSizeRange))objc_msgSend)(node,selector,fit);
                if (RVCan(layout,"size",@"{CGSize=dd}@:")) {
                    CGSize size=((CGSize(*)(id,SEL))objc_msgSend)(layout,sel_registerName("size"));
                    if (fabs(size.width-width)<1.1 && size.height>width*.5625+24 && size.height<width*.5625+340)
                        heights[a.indexPath]=@(size.height);
                }
            } @finally {
                ((id(*)(id,SEL,RVAdSizeRange))objc_msgSend)(node,selector,original);
            }
        }
    }
    return heights;
}
static BOOL RVHomeSamePaths(RVHomePlan *a,RVHomePlan *b) {
    if (a.cells.count!=b.cells.count) return NO;
    for (NSIndexPath *path in a.cells) if (!b.cells[path]) return NO;
    return YES;
}
static RVHomePreview *RVHomePreviewPlan(RVHomeState *s,int destination,CGPoint focus) {
    UICollectionView *list=s.list;
    int current=RVHomeColumns(list);
    CGFloat width=RVHomeWidth(list);
    NSUInteger generation=RVHomeGeneration(s.owner);
    NSIndexPath *anchor=RVHomeAnchor(list,focus);
    if (!anchor || s.busy || s.mounts.count || (current>1 && !s.plan)) return nil;
    RVHomeMeasure *m=nil;
    if (s.measure && s.generation==generation && fabs(s.measure.width-width)<.25) {
        // Classification is independent of the destination width.
        m=[RVHomeMeasure new];m.columns=destination;m.width=width;
        m.roles=s.measure.roles;m.videos=s.measure.videos;
    } else m=RVHomeMeasureList(s,destination);
    if (!m || !m.videos) return nil;

    // Read the same unprojected pass used by prepareLayout. The current
    // compact frames already share rows and must never be packed again.
    CGSize size=CGSizeZero;
    NSArray *source=nil;
    RVHomePlan *start=s.plan;
    if (!s.seenLayouts || s.seenGeneration!=generation || fabs(width-s.seenWidth)>.25) {
        s.seenLayouts=[NSMutableDictionary dictionary];s.seenGeneration=generation;s.seenWidth=width;
    }
    RVHomePlan *target=s.seenLayouts[@(destination)];
    if (target && current!=1 && !RVHomeSamePaths(start,target)) target=nil;
    if (current==1 || !target) {
        s.busy=YES;
        @try { source=RVHomeNativePass(s.layout,&size); }
        @finally { s.busy=NO; }
        if (!source.count || source.count>20000) return nil;
    }
    if (current==1) {
        NSMutableDictionary *cells=[NSMutableDictionary dictionary];
        for (UICollectionViewLayoutAttributes *a in source)
            if (a.representedElementCategory==UICollectionElementCategoryCell) cells[a.indexPath]=[a copy];
        start=[RVHomePlan new];start.cells=cells;start.size=size;
    }
    if (!start.cells[anchor]) return nil;
    s.seenLayouts[@(current)]=start;
    s.measuredHeights=0;
    if (current==1 && target && !RVHomeSamePaths(start,target)) target=nil;
    if (!target) {
        target=RVHomeProject(s,m,source,size,YES);
        if (target.cells[anchor]) {
            @try { m.heights=RVHomeFitRows(s,m,start,target,anchor); }
            @catch (NSException *ex) { m.heights=nil; }
            s.measuredHeights=m.heights.count;
            if (m.heights.count) target=RVHomeProject(s,m,source,size,YES);
        }
    }
    if (!target.cells[anchor] || target.cells.count!=start.cells.count) return nil;

    // Match RVHomeCommit's focus, viewport insets and top/bottom clamping.
    CGRect viewport=list.bounds;
    UIEdgeInsets insets=list.adjustedContentInset;
    CGFloat offset=hcOffset(RVHomeRect(start.cells[anchor].frame),RVHomeRect(target.cells[anchor].frame),
        viewport.origin.y,focus.y-viewport.origin.y,-insets.top,
        target.size.height-viewport.size.height+insets.bottom);
    CGFloat shift=viewport.origin.y-offset;
    NSMutableArray *paths=[NSMutableArray array];
    NSMutableData *old=[NSMutableData data],*end=[NSMutableData data],*roles=[NSMutableData data];
    NSMutableDictionary *mounts=[NSMutableDictionary dictionary];
    NSUInteger videos=0,entering=0;
    for (NSIndexPath *path in [start.cells.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        UICollectionViewLayoutAttributes *a=start.cells[path],*b=target.cells[path];
        if (!b) return nil;
        CGRect f=a.frame,g=CGRectOffset(b.frame,0,shift);
        if (a.hidden || CGRectIsEmpty(f) || f.size.height<18 || CGRectIsEmpty(g)) continue;
        BOOL visible=CGRectIntersectsRect(f,viewport),arrives=CGRectIntersectsRect(g,viewport);
        if (!visible && !arrives) continue;
        if (paths.count>=96) return nil;
        HCRole role=(HCRole)[m.roles[path] integerValue];
        if (role==HCVideo && arrives) { videos++;if (!visible) entering++; }
        if (!visible) {
            // Keep the source size so Texture can display the native cell.
            // Its model frame now intersects the viewport. The transform
            // starts at the original offscreen position.
            UICollectionViewLayoutAttributes *placed=[a copy];
            CGRect frame=f;
            frame.origin=CGPointMake(CGRectGetMidX(g)-f.size.width*.5,CGRectGetMidY(g)-f.size.height*.5);
            placed.frame=frame;mounts[path]=placed;
        }
        HCFrame before=RVHomeRect(f),after=RVHomeRect(g);
        HCItem item={role,g.size.height};
        [old appendBytes:&before length:sizeof(before)];[end appendBytes:&after length:sizeof(after)];
        [roles appendBytes:&item length:sizeof(item)];[paths addObject:path];
    }
    if (!paths.count) return nil;
    RVHomePreview *p=[RVHomePreview new];p.from=old;p.to=end;p.paths=paths;p.roles=roles;
    p.generation=generation;p.destination=destination;p.cells=[NSHashTable weakObjectsHashTable];
    p.anchor=anchor;p.mounts=mounts;
    s.previewVideos=videos;s.enteringVideos=entering;s.mountedVideos=0;
    return p;
}
static void RVHomePreviewScale(UICollectionView *list,CGFloat scale,CGPoint focus) {
    RVHomeState *s=RVHomeGet(list);
    if (!s || s.dirty || s.changing || RVHomeUpdating(list) || UIAccessibilityIsReduceMotionEnabled()) {
        RVHomeEndPreview(s,YES);return;
    }
    int columns=RVHomeColumns(list);
    CGFloat fraction=hcPinchFraction(scale,columns,RVHomeMaxColumns(list));
    int destination=columns+(scale<1 ? 1 : -1);
    [CATransaction begin];[CATransaction setDisableActions:YES];
    @try {
        if (s.preview && (s.preview.destination!=destination || s.preview.generation!=RVHomeGeneration(s.owner)))
            RVHomeEndPreview(s,NO);
        if (fraction<=0) { RVHomeEndPreview(s,NO);return; }
        if (!s.preview) {
            CFTimeInterval began=CACurrentMediaTime();
            s.preview=RVHomePreviewPlan(s,destination,focus);
            s.planMS=1000*(CACurrentMediaTime()-began);
            if (s.preview.mounts.count) {
                s.mounts=s.preview.mounts;
                [s.layout invalidateLayout];
                [list layoutIfNeeded];
            }
        }
        RVHomePreview *p=s.preview;
        if (!p) return;
        p.fraction=fraction;
        const HCFrame *from=p.from.bytes,*to=p.to.bytes;
        const HCItem *items=p.roles.bytes;
        NSUInteger live=0,anchors=0,measured=0,mounted=0;
        p.incomplete=NO;
        for (NSUInteger i=0;i<p.paths.count;i++) {
            UICollectionViewCell *cell=[list cellForItemAtIndexPath:p.paths[i]];
            if (!cell || !cell.window) { p.incomplete=YES;continue; }
            [p.cells addObject:cell];
            HCFrame f=hcTween(from[i],to[i],fraction);
            RVHomeCaption *caption=objc_getAssociatedObject(cell,&RVHomeCaptionKey);
            if (items[i].role==HCVideo) {
                if (p.mounts[p.paths[i]]) mounted++;
                if (!caption) caption=RVHomeMakeCaption(list,cell,p.paths[i],destination,to[i].w);
                if (!caption) p.incomplete=YES;
                anchors+=RVHomeAnchorOverlays(cell,from[i].w,f.w);
            }
            if (caption) {
                RVHomeLayoutCaption(caption,f,fraction);live++;
                if (caption.measured) measured++;
            }
            double dx,dy;
            HCFrame base=from[i];
            UICollectionViewLayoutAttributes *placed=p.mounts[p.paths[i]];
            if (placed) base=RVHomeRect(placed.frame);
            CGFloat ratio=hcMediaTransform(base,f,&dx,&dy);
            CATransform3D t=CATransform3DMakeScale(ratio,ratio,1);
            t.m41=dx;t.m42=dy;
            if (!objc_getAssociatedObject(cell.layer,&RVHomeTransformKey)) {
                [cell.layer removeAnimationForKey:@"RVPort.Home.return"];
                [cell.layer removeAnimationForKey:@"RVPort.Home.spread"];
            }
            RVHomeDrive(cell.layer,t);
        }
        s.mountedVideos=mounted;
        s.liveLabels=live;s.anchoredOverlays=anchors;s.measuredTargets=measured;
        s.previewSteps++;
    } @catch (NSException *ex) { RVHomeEndPreview(s,YES); }
    @finally { [CATransaction commit]; }
}
@implementation RVHomePreview
- (void)settleFrame:(CADisplayLink *)link {
    RVHomeState *state=self.owner;
    UICollectionView *list=state.list;
    if (state.preview!=self) { [link invalidate];return; }
    CGFloat elapsed=hcSettleTime(self.elapsed,link.targetTimestamp-self.lastTick);
    self.lastTick=link.targetTimestamp;self.elapsed=elapsed;
    if ((!self.finishing && elapsed>=self.duration) || !list.window || state.dirty || state.changing || RVHomeUpdating(list) ||
        self.generation!=RVHomeGeneration(state.owner)) {
        RVHomeEndPreview(state,NO);return;
    }
    CGFloat p=hcSettle(self.initial,self.finishing ? 1 : 0,self.velocity,self.duration,elapsed);
    state.settleSteps++;
    RVHomePreviewScale(list,hcPreviewScale(self.destination>RVHomeColumns(list) ? -p : p),CGPointZero);
    if (elapsed>=self.duration) { [link invalidate];self.returnLink=nil;self.finishing=NO; }
}
@end
static void RVHomeSettle(RVHomeState *s,BOOL finish) {
    RVHomePreview *p=s.preview;
    if (!p) return;
    if (p.returnLink) {
        if (p.finishing==finish) return;
        [p.returnLink invalidate];p.returnLink=nil;
        p.velocity=0;
    }
    if (UIAccessibilityIsReduceMotionEnabled() || !s.list.window || s.dirty || s.changing ||
        RVHomeUpdating(s.list) || p.generation!=RVHomeGeneration(s.owner)) {
        RVHomeEndPreview(s,NO);return;
    }
    p.owner=s;p.initial=p.fraction;p.lastTick=CACurrentMediaTime();p.elapsed=0;p.finishing=finish;
    if (p.lastTick-p.lastMotion>.055) p.velocity=0;
    p.duration=.115+.145*sqrt(finish ? 1-p.initial : p.initial);
    CADisplayLink *link=[CADisplayLink displayLinkWithTarget:p selector:@selector(settleFrame:)];
    p.returnLink=link;
    RVHomeStartFrames(link,s.list);
}
static void RVHomeGestureEnded(UICollectionView *list,BOOL commit) {
    RVHomeState *s=RVHomeGet(list);RVHomePreview *p=s.preview;
    if (!p) return;
    if (!commit) { RVHomeSettle(s,NO);return; }
    if (p.fraction<1) RVHomeSettle(s,YES);
}
