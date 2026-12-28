// SPDX-License-Identifier: MIT
// Keep collection layout attributes intact. Temporarily drive the mounted
// layers during the gesture and restore them before native measurement.
@interface RVHomePreview : NSObject
@property(nonatomic,strong) NSArray<NSIndexPath *> *paths;
@property(nonatomic,strong) NSData *from,*to,*roles;
@property(nonatomic) int destination;
@property(nonatomic) CGFloat fraction;
@property(nonatomic) NSUInteger generation;
@property(nonatomic,strong) NSHashTable<UICollectionViewCell *> *cells;
@property(nonatomic,weak) RVHomeState *owner;
@property(nonatomic,weak) CADisplayLink *returnLink;
@property(nonatomic) CFTimeInterval began;
@property(nonatomic) CGFloat initial;
@property(nonatomic) BOOL finishing;
- (void)settleFrame:(CADisplayLink *)link;
@end

static void RVHomeEndPreview(RVHomeState *s,BOOL springBack) {
    RVHomePreview *preview=s.preview;
    if (!preview) return;
    [preview.returnLink invalidate];
    s.preview=nil;
    for (UICollectionViewCell *cell in preview.cells.allObjects) {
        CALayer *layer=cell.layer;
        CALayer *shown=layer.presentationLayer;
        CATransform3D start=shown ? shown.transform : layer.transform;
        RVHomeReleaseCaption(cell);
        if (!springBack || !cell.window || UIAccessibilityIsReduceMotionEnabled()) continue;
        CABasicAnimation *back=[CABasicAnimation animationWithKeyPath:@"transform"];
        // The title becomes native again here. Only translate its return,
        // so cancellation never zooms or distorts the type.
        back.fromValue=[NSValue valueWithCATransform3D:CATransform3DMakeTranslation(start.m41,start.m42,0)];
        back.toValue=[NSValue valueWithCATransform3D:layer.transform];
        back.duration=.18;back.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
        [layer addAnimation:back forKey:@"RVPort.Home.return"];
    }
}
static RVHomePreview *RVHomePreviewPlan(RVHomeState *s,int destination,CGPoint focus) {
    UICollectionView *list=s.list;
    NSArray *paths=[list.indexPathsForVisibleItems sortedArrayUsingSelector:@selector(compare:)];
    NSUInteger count=paths.count;
    if (!count || count>96) return nil;
    NSArray *sections=RVObject(s.owner,"sectionControllers");
    if (![sections isKindOfClass:NSArray.class] || (NSInteger)sections.count!=list.numberOfSections) return nil;
    NSMutableData *old=[NSMutableData dataWithLength:count*sizeof(HCFrame)];
    NSMutableData *target=[NSMutableData dataWithLength:count*sizeof(HCFrame)];
    NSMutableData *roles=[NSMutableData dataWithLength:count*sizeof(HCItem)];
    HCFrame *from=old.mutableBytes,*to=target.mutableBytes;HCItem *items=roles.mutableBytes;
    CGFloat width=RVHomeWidth(list),newWidth=hcWidth(width,destination),best=CGFLOAT_MAX;
    NSUInteger anchor=0;
    BOOL rtl=list.effectiveUserInterfaceLayoutDirection==UIUserInterfaceLayoutDirectionRightToLeft;
    for (NSUInteger i=0;i<count;i++) {
        NSIndexPath *path=paths[i];
        if ((NSUInteger)path.section>=sections.count) return nil;
        CGRect f=[s.layout layoutAttributesForItemAtIndexPath:path].frame;
        if (CGRectIsEmpty(f)) return nil;
        from[i]=(HCFrame){f.origin.x,f.origin.y,f.size.width,f.size.height};
        HCRole role=(HCRole)[s.measure.roles[path] integerValue];
        if (!s.measure && !path.item && [list numberOfItemsInSection:path.section]==1) {
            id entry=RVHomeEntry(sections[path.section],0);
            if (entry) {
                NSNumber *known=[s.known objectForKey:entry];
                if (!known) { known=@(RVHomeRoleForEntry(entry));[s.known setObject:known forKey:entry]; }
                role=(HCRole)known.integerValue;
            }
        }
        if (role==HCFull && f.size.height<=8.01) role=HCSpacer;
        CGFloat h=f.size.height;
        if (role==HCVideo) h=MAX(52,h+(newWidth-f.size.width)*9/16);
        items[i]=(HCItem){role,h};
        if (f.size.height>24) {
            CGFloat dx=MAX(0,MAX(CGRectGetMinX(f)-focus.x,focus.x-CGRectGetMaxX(f)));
            CGFloat dy=MAX(0,MAX(CGRectGetMinY(f)-focus.y,focus.y-CGRectGetMaxY(f)));
            CGFloat d=hypot(dx,dy);
            if (d<best) { best=d;anchor=i; }
        }
    }
    double height=0;
    if (destination==1) {
        for (NSUInteger i=0;i<count;i++) {
            to[i]=(HCFrame){0,height,width,items[i].height};height+=items[i].height;
        }
    } else if (!hcPlan(items,count,width,destination,to,&height)) return nil;
    double y=focus.y-to[anchor].y-to[anchor].h*fmin(1,fmax(0,(focus.y-from[anchor].y)/from[anchor].h));
    for (NSUInteger i=0;i<count;i++) {
        to[i].y+=y;
        if (rtl) to[i].x=width-to[i].x-to[i].w;
    }
    RVHomePreview *p=[RVHomePreview new];p.from=old;p.to=target;p.paths=paths;p.roles=roles;
    p.generation=RVHomeGeneration(s.owner);p.destination=destination;p.cells=[NSHashTable weakObjectsHashTable];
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
        if (!s.preview) s.preview=RVHomePreviewPlan(s,destination,focus);
        RVHomePreview *p=s.preview;
        if (!p) return;
        p.fraction=fraction;
        const HCFrame *from=p.from.bytes,*to=p.to.bytes;
        const HCItem *items=p.roles.bytes;
        NSUInteger live=0,anchors=0,measured=0;
        for (NSUInteger i=0;i<p.paths.count;i++) {
            UICollectionViewCell *cell=[list cellForItemAtIndexPath:p.paths[i]];
            if (!cell || from[i].h<18) continue;
            [p.cells addObject:cell];
            HCFrame f=hcTween(from[i],to[i],fraction);
            RVHomeCaption *caption=objc_getAssociatedObject(cell,&RVHomeCaptionKey);
            if (items[i].role==HCVideo) {
                if (!caption) caption=RVHomeMakeCaption(list,cell,p.paths[i],destination,to[i].w);
                anchors+=RVHomeAnchorOverlays(cell,from[i].w,f.w);
            }
            if (caption) {
                RVHomeLayoutCaption(caption,f,fraction);live++;
                if (caption.measured) measured++;
            }
            double dx,dy;
            CGFloat ratio=hcMediaTransform(from[i],f,&dx,&dy);
            CATransform3D t=CATransform3DMakeScale(ratio,ratio,1);
            t.m41=dx;t.m42=dy;
            [cell.layer removeAnimationForKey:@"RVPort.Home.return"];
            [cell.layer removeAnimationForKey:@"RVPort.Home.spread"];
            RVHomeDrive(cell.layer,t);
        }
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
    CGFloat left=MAX(0,1-(link.targetTimestamp-self.began)/(self.finishing ? .098 : .18));
    if ((!self.finishing && left<=0) || !list.window || state.dirty || state.changing || RVHomeUpdating(list) ||
        self.generation!=RVHomeGeneration(state.owner)) {
        RVHomeEndPreview(state,NO);return;
    }
    CGFloat p=self.finishing ? 1-(1-self.initial)*left*left : self.initial*left*left;
    RVHomePreviewScale(list,hcPreviewScale(self.destination>RVHomeColumns(list) ? -p : p),CGPointZero);
    if (left<=0) { [link invalidate];self.returnLink=nil;self.finishing=NO; }
}
@end
static void RVHomeSettle(RVHomeState *s,BOOL finish) {
    RVHomePreview *p=s.preview;
    if (!p || p.returnLink) return;
    if (UIAccessibilityIsReduceMotionEnabled() || !s.list.window || s.dirty || s.changing ||
        RVHomeUpdating(s.list) || p.generation!=RVHomeGeneration(s.owner)) {
        RVHomeEndPreview(s,NO);return;
    }
    p.owner=s;p.initial=p.fraction;p.began=CACurrentMediaTime();p.finishing=finish;
    CADisplayLink *link=[CADisplayLink displayLinkWithTarget:p selector:@selector(settleFrame:)];
    p.returnLink=link;
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}
static void RVHomeGestureEnded(UICollectionView *list,BOOL commit) {
    RVHomeState *s=RVHomeGet(list);RVHomePreview *p=s.preview;
    if (!p) return;
    if (!commit) { RVHomeSettle(s,NO);return; }
    if (p.fraction<1) RVHomeSettle(s,YES);
    // Give an accepted snap time to take over the current presentation.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,300*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (s.preview==p) RVHomeSettle(s,NO);
    });
}
