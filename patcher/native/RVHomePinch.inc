// SPDX-License-Identifier: MIT
// One recognizer per Home collection. A completed two-finger pinch can
// request one change. Tracking never resizes cells under the user's fingers.
static const void *RVHomePinchKey=&RVHomePinchKey;
@interface RVHomePinchTarget : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) id owner;
@property(nonatomic,weak) UICollectionView *list;
@property(nonatomic,weak) UIPinchGestureRecognizer *recognizer;
@property(nonatomic) BOOL armed;
@property(nonatomic) int columns;
@property(nonatomic) int maximum;
@property(nonatomic) NSUInteger generation;
@property(nonatomic) CGPoint focus;
@property(nonatomic) CGSize size;
@property(nonatomic,weak) CADisplayLink *trackingLink;
@property(nonatomic,weak) CALayer *probe;
@property(nonatomic) CGFloat previousWidth,progress,initialSpan,touchSpan;
@property(nonatomic,weak) UITouch *firstTouch;
@end

@implementation RVHomePinchTarget
- (CGFloat)span {
    UIPinchGestureRecognizer *g=self.recognizer;
    UIWindow *window=self.list.window;
    if (!window || g.numberOfTouches!=2) return 0;
    CGPoint a=[g locationOfTouch:0 inView:window],b=[g locationOfTouch:1 inView:window];
    return hypot(a.x-b.x,a.y-b.y);
}
- (void)advance:(CGFloat)dt force:(BOOL)force {
    CGFloat span=[self span];
    if (span<=0) return;
    CGFloat goal=hcTravel(self.initialSpan,span,self.columns,self.maximum);
    CGFloat previous=self.progress;
    CGFloat next=hcFollow(previous,goal,dt);
    RVHomeState *state=RVHomeGet(self.list);
    if (!force && next==previous && (state.preview || !next)) return;
    RVHomePreviewScale(self.list,hcPreviewScale(next),self.focus);
    self.progress=state.preview ? next : 0;
}
// Read the previous display frame before applying the next scale.
- (void)trackFrame:(CADisplayLink *)link {
    UICollectionView *list=self.list;
    UIPinchGestureRecognizer *gesture=self.recognizer;
    RVHomeState *state=RVHomeGet(list);
    if (!self.armed || !list.window || gesture.view!=list || !state ||
        (gesture.state!=UIGestureRecognizerStateBegan && gesture.state!=UIGestureRecognizerStateChanged)) {
        [link invalidate];return;
    }
    if (gesture.numberOfTouches!=2) return;
    if (self.generation!=RVHomeGeneration(self.owner) || !CGSizeEqualToSize(self.size,list.bounds.size)) {
        self.armed=NO;[link invalidate];RVHomeEndPreview(state,NO);return;
    }
    RVHomePreview *preview=state.preview;
    BOOL refresh=NO;
    CALayer *sample=nil;
    for (UICollectionViewCell *cell in preview.cells.allObjects) {
        CALayer *layer=cell.layer;
        RVHomeTransform *record=objc_getAssociatedObject(layer,&RVHomeTransformKey);
        if (!record || !cell.window) continue;
        if (!CATransform3DEqualToTransform(layer.transform,record.applied)) refresh=YES;
        if (fabs(record.applied.m11-1)<.0001) continue;
        CALayer *shown=layer.presentationLayer;
        if (shown && CGRectIntersectsRect(shown.frame,list.bounds) && (!sample || layer==self.probe)) sample=layer;
    }
    if (sample) {
        CGFloat width=sample.presentationLayer.frame.size.width;
        state.trackedFrames++;
        if (sample==self.probe && fabs(self.previousWidth-width)>.25 &&
            preview.fraction>0 && preview.fraction<1) {
            state.presentedSteps++;
            CGFloat w=sample.bounds.size.width;
            if (fabs(width-w)>fabs(self.previousWidth-w)) state.advancingSteps++;
            else state.returningSteps++;
        }
        self.probe=sample;self.previousWidth=width;state.displayedWidth=width;
    } else self.probe=nil;
    [self advance:link.targetTimestamp-link.timestamp force:refresh || preview.incomplete];
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch {
    UICollectionView *list=self.list;
    if (!list || gesture!=self.recognizer || !self.owner || touch.window!=list.window) return NO;
    if (self.armed) { self.armed=NO;RVHomeGestureEnded(list,NO);return NO; }
    if (touch.type!=UITouchTypeDirect) return NO;
    UIView *view=touch.view;
    for (;view && view!=list;view=view.superview) {
        if ([view isKindOfClass:UIControl.class]) return NO;
        if ([view isKindOfClass:UIScrollView.class]) {
            UIScrollView *nested=(UIScrollView *)view;
            UIEdgeInsets inset=nested.adjustedContentInset;
            if (nested.scrollEnabled && (nested.alwaysBounceHorizontal ||
                nested.contentSize.width+inset.left+inset.right>nested.bounds.size.width+1 ||
                nested.maximumZoomScale>nested.minimumZoomScale)) return NO;
        }
        NSString *name=NSStringFromClass(view.class);
        if ([name containsString:@"PlayerView"] || [name containsString:@"Overlay"] ||
            [name containsString:@"Scrubber"] || [name containsString:@"Button"] ||
            [name containsString:@"ActionSheet"]) return NO;
    }
    if (view!=list) return NO;
    UITouch *first=self.firstTouch;
    if (!first || first==touch || first.phase==UITouchPhaseEnded || first.phase==UITouchPhaseCancelled ||
        first.window!=touch.window) {
        self.firstTouch=touch;self.touchSpan=0;
    } else {
        CGPoint a=[first locationInView:list.window],b=[touch locationInView:list.window];
        self.touchSpan=hypot(a.x-b.x,a.y-b.y);self.firstTouch=nil;
    }
    return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)gesture {
    UICollectionView *list=self.list;
    self.armed=NO;
    return gesture==self.recognizer && list && gesture.view==list && gesture.numberOfTouches==2 &&
        self.owner && RVHomeEligible(self.owner,list) && RVHomeMaxColumns(list)>1;
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture
    shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)other {
    UICollectionView *list=self.list;
    // Preserve ordinary scrolling and the existing three-finger settings
    // shortcut without replacing either native recognizer's delegate.
    return gesture==self.recognizer && list && (other==list.panGestureRecognizer ||
        (list.window && other==objc_getAssociatedObject(list.window,RVGestureKey)));
}
- (void)pinch:(UIPinchGestureRecognizer *)gesture {
    UICollectionView *list=self.list;
    id owner=self.owner;
    if (!owner || !list || gesture!=self.recognizer || gesture.view!=list || !list.window) {
        self.armed=NO;RVHomeGestureEnded(list,NO);return;
    }
    UIGestureRecognizer *settings=objc_getAssociatedObject(list.window,RVGestureKey);
    if (settings.numberOfTouches>=3 || settings.state==UIGestureRecognizerStateBegan ||
        settings.state==UIGestureRecognizerStateChanged) { self.armed=NO;RVHomeGestureEnded(list,NO);return; }
    if (gesture.state==UIGestureRecognizerStateBegan) {
        [self.trackingLink invalidate];self.probe=nil;
        RVHomeState *state=RVHomeGet(list);
        if (state.preview) state.requests++;
        RVHomeEndPreview(RVHomeGet(list),NO);
        self.columns=RVHomeColumns(list);
        self.maximum=RVHomeMaxColumns(list);
        self.size=list.bounds.size;
        self.generation=[(RVAdDisplayState *)objc_getAssociatedObject(owner,RVAdDisplayKey) generation];
        // Capture the centroid while both fingers are still down. At .ended
        // UIKit may already report just the last finger or no fingers.
        self.focus=[gesture locationInView:list];
        self.armed=gesture.numberOfTouches==2 && CGRectContainsPoint(list.bounds,self.focus) &&
            self.columns>=1 && self.columns<=self.maximum;
        if (self.armed) {
            CGFloat span=[self span];
            CGFloat baseline=span/MAX(.01,gesture.scale);
            self.initialSpan=self.touchSpan>10 && fabs(self.touchSpan-baseline)<40 ? self.touchSpan : baseline;
            self.touchSpan=0;self.progress=0;
            [self advance:1./120 force:YES];
            CADisplayLink *link=[CADisplayLink displayLinkWithTarget:self selector:@selector(trackFrame:)];
            self.trackingLink=link;
            [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        }
        return;
    }
    if (!self.armed) return;
    if (gesture.state==UIGestureRecognizerStateChanged) {
        if (gesture.numberOfTouches>2 || self.generation!=RVHomeGeneration(owner) ||
            !CGSizeEqualToSize(self.size,list.bounds.size)) {
            self.armed=NO;RVHomeGestureEnded(list,NO);
        } else if (!self.trackingLink || !RVHomeGet(list).preview) {
            [self advance:1./120 force:NO];
        }
        return;
    }
    self.armed=NO;
    [self.trackingLink invalidate];
    if (gesture.state!=UIGestureRecognizerStateEnded || !RVHomeEligible(owner,list) ||
        !CGSizeEqualToSize(self.size,list.bounds.size) || !CGRectContainsPoint(list.bounds,self.focus) ||
        self.columns!=RVHomeColumns(list) || self.maximum!=RVHomeMaxColumns(list) ||
        self.generation!=[(RVAdDisplayState *)objc_getAssociatedObject(owner,RVAdDisplayKey) generation]) {
        RVHomeGestureEnded(list,NO);return;
    }
    int next=hcSnap(self.columns,self.maximum,gesture.scale,1);
    if (next!=self.columns && RVHomeGet(list).preview.destination!=next) {
        CGFloat first=next>self.columns ? -.08 : .08;
        RVHomePreviewScale(list,hcPreviewScale(first),self.focus);
    }
    RVHomeGestureEnded(list,next!=self.columns);
    if (next!=self.columns && next>=1 && next<=self.maximum)
        RVHomeRequestColumns(owner,list,next,self.focus);
}
@end

static void RVHomeAttachPinch(id owner,UICollectionView *list) {
    if (!NSThread.isMainThread || !owner || ![list isKindOfClass:UICollectionView.class]) return;
    RVHomePinchTarget *target=objc_getAssociatedObject(list,RVHomePinchKey);
    if (target && target.owner==owner && target.recognizer.view==list) return;
    if (target) {
        target.armed=NO;
        [target.trackingLink invalidate];
        UIPinchGestureRecognizer *old=target.recognizer;
        if (old.view==list) [list removeGestureRecognizer:old];
        objc_setAssociatedObject(list,RVHomePinchKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (!RVHomeEligible(owner,list)) return;
    target=[RVHomePinchTarget new];target.owner=owner;target.list=list;
    UIPinchGestureRecognizer *pinch=[[UIPinchGestureRecognizer alloc] initWithTarget:target action:@selector(pinch:)];
    pinch.delegate=target;pinch.delaysTouchesBegan=NO;pinch.delaysTouchesEnded=NO;
    target.recognizer=pinch;
    objc_setAssociatedObject(list,RVHomePinchKey,target,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [list addGestureRecognizer:pinch];
}
