// SPDX-License-Identifier: MIT
// One recognizer per Home collection. A completed two-finger pinch can
// request one change. Tracking never resizes cells under the user's fingers.
static const void *RVHomePinchKey=&RVHomePinchKey;
// Use the original pair of touches throughout a pinch. UIKit's standard
// pinch only starts reporting after its own recognition threshold.
@interface RVHomeSpanGesture : UIGestureRecognizer
@property(nonatomic,strong) UITouch *fingerA,*fingerB;
@property(nonatomic) CGFloat initialSpan,span,speed;
@property(nonatomic) NSTimeInterval sampled;
@property(nonatomic) CFTimeInterval movementTime;
@end
@implementation RVHomeSpanGesture
- (CGFloat)distance {
    UIWindow *window=self.view.window;
    if (!window || !self.fingerA || !self.fingerB) return 0;
    CGPoint a=[self.fingerA locationInView:window],b=[self.fingerB locationInView:window];
    return hypot(a.x-b.x,a.y-b.y);
}
- (void)abortPair {
    self.state=self.state==UIGestureRecognizerStatePossible ? UIGestureRecognizerStateFailed : UIGestureRecognizerStateCancelled;
}
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *touch in touches) {
        if (!self.fingerA) self.fingerA=touch;
        else if (!self.fingerB) self.fingerB=touch;
        else { [self abortPair];return; }
    }
    if (!self.fingerB) return;
    self.initialSpan=[self distance];self.span=self.initialSpan;self.sampled=event.timestamp;
    RVHomeState *s=RVHomeGet(self.view);s.pinchPairs++;
    if (self.initialSpan<10) [self abortPair];
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    if (!self.fingerB) return;
    CGFloat span=[self distance];
    if (span<=0 || !isfinite(span)) return;
    NSTimeInterval dt=event.timestamp-self.sampled;
    if (dt>0) {
        CGFloat speed=(span-self.span)/MAX(dt,.004);
        self.speed=dt>.09 || speed*self.speed<=0 ? speed : .65*speed+.35*self.speed;
        self.sampled=event.timestamp;
    }
    self.span=span;
    if (self.state==UIGestureRecognizerStatePossible) {
        if (!hcPinchStarts(self.initialSpan,span)) return;
        self.movementTime=CACurrentMediaTime();
        self.state=UIGestureRecognizerStateBegan;
    } else self.state=UIGestureRecognizerStateChanged;
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    if (self.state==UIGestureRecognizerStatePossible) { [self abortPair];return; }
    CGFloat span=[self distance];
    if (span>0 && isfinite(span)) self.span=span;
    self.state=UIGestureRecognizerStateEnded;
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self abortPair];
}
- (void)reset {
    [super reset];
    self.fingerA=nil;self.fingerB=nil;
    self.initialSpan=0;self.span=0;self.speed=0;self.sampled=0;self.movementTime=0;
}
@end

@interface RVHomePinchTarget : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) id owner;
@property(nonatomic,weak) UICollectionView *list;
@property(nonatomic,weak) RVHomeSpanGesture *recognizer;
@property(nonatomic) BOOL armed;
@property(nonatomic) int columns;
@property(nonatomic) int maximum;
@property(nonatomic) NSUInteger generation;
@property(nonatomic) CGPoint focus;
@property(nonatomic) CGSize size;
@property(nonatomic,weak) CADisplayLink *trackingLink;
@property(nonatomic,weak) CADisplayLink *commitLink;
@property(nonatomic,weak) RVHomeState *pending;
@property(nonatomic) CFTimeInterval deadline,lastFrame,sampledAt;
@property(nonatomic) CGFloat releaseY,lastSpan,spanVelocity;
@property(nonatomic) int destination;
@property(nonatomic) BOOL retriedPreview;
@property(nonatomic,weak) CALayer *probe;
@property(nonatomic) CGFloat previousWidth,progress,initialSpan;
@end

@implementation RVHomePinchTarget
- (void)samplePinch {
    RVHomeSpanGesture *g=self.recognizer;
    self.spanVelocity=g.speed;
    self.lastSpan=g.span;self.sampledAt=CACurrentMediaTime();
}
- (void)advanceAt:(CFTimeInterval)now force:(BOOL)force touch:(BOOL)touch {
    // The recognizer reports a reliable span in its touch callback. Between
    // events the display link can finish catching up to that exact sample.
    CGFloat span=self.lastSpan;
    if (span<=0 || !isfinite(span)) return;
    CGFloat goal=hcFeedback(self.initialSpan,span,self.columns,self.maximum);
    CGFloat previous=self.progress;
    RVHomeState *state=RVHomeGet(self.list);
    CGFloat dt=now-self.lastFrame;
    if (!state.preview) dt=MAX(dt,1./90);
    if (!force && dt<.002) return;
    CGFloat next=hcFollow(previous,goal,dt);
    if (!force && next==previous && (state.preview || !next)) return;
    self.lastFrame=now;
    RVHomePreviewScale(self.list,hcPreviewScale(next),self.focus);
    self.progress=state.preview ? next : 0;
    if (state.preview && dt>0 && next!=previous) {
        if (state.firstPreviewMS<0 && state.preview.cells.count)
            state.firstPreviewMS=1000*(CACurrentMediaTime()-self.recognizer.movementTime);
        if (touch) state.touchUpdates++;
        state.lastInteractiveFraction=next;
        state.preview.velocity=(fabs(next)-fabs(previous))/dt;
        state.preview.lastMotion=CACurrentMediaTime();
    }
}
// Keep the final preview in place until UIKit releases the pan and Texture
// is ready. A new pinch invalidates this link before it can change columns.
- (void)commitFrame:(CADisplayLink *)link {
    UICollectionView *list=self.list;
    RVHomeState *s=self.pending;
    if (link!=self.commitLink || !s || s!=RVHomeGet(list) || s.owner!=self.owner) {
        [link invalidate];return;
    }
    BOOL valid=list.window && self.generation==RVHomeGeneration(s.owner) &&
        CGSizeEqualToSize(self.size,list.bounds.size) && self.columns==RVHomeColumns(list) &&
        self.maximum==RVHomeMaxColumns(list) && s.layout==list.collectionViewLayout;
    BOOL scrolled=fabs(self.releaseY-list.contentOffset.y)>40;
    BOOL expired=link.timestamp>=self.deadline;
    if (!valid || scrolled || expired) {
        [link invalidate];self.pending=nil;
        if (expired) s.expiredSnaps++;
        s.stage=scrolled ? @"scroll_won" : @"pinch_interrupted";
        RVHomeGestureEnded(list,NO);return;
    }
    if (list.tracking || list.dragging || s.dirty || s.changing || RVHomeUpdating(list)) return;
    if (list.decelerating) [list setContentOffset:list.contentOffset animated:NO];
    // A flick may end before the first safe collection layout. Give it
    // one animated handoff now instead of jumping directly to remeasurement.
    if (!s.preview && !self.retriedPreview && !UIAccessibilityIsReduceMotionEnabled() &&
        self.deadline-link.timestamp>.34) {
        self.retriedPreview=YES;s.previewRetries++;
        CGFloat seed=self.destination>self.columns ? -.04 : .04;
        RVHomePreviewScale(list,hcPreviewScale(seed),self.focus);
        if (s.preview) { RVHomeGestureEnded(list,YES);return; }
    }
    if (s.preview.finishing) return;
    [link invalidate];self.pending=nil;
    NSUInteger serial=s.serial;
    @try { RVHomeCommit(s,self.destination,self.focus); }
    @catch (NSException *ex) { RVHomeRestore(s,@"transition_unavailable"); }
    if (serial==s.serial) RVHomeGestureEnded(list,NO);
}
// Read the previous display frame before applying the next scale.
- (void)trackFrame:(CADisplayLink *)link {
    UICollectionView *list=self.list;
    RVHomeSpanGesture *gesture=self.recognizer;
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
        if (sample && layer!=self.probe) continue;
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
    [self advanceAt:CACurrentMediaTime() force:refresh || preview.incomplete touch:NO];
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch {
    UICollectionView *list=self.list;
    if (!list || gesture!=self.recognizer || !self.owner || touch.window!=list.window) return NO;
    if (self.armed) { self.armed=NO;RVHomeGestureEnded(list,NO);return NO; }
    if (touch.type!=UITouchTypeDirect) return NO;
    RVHomeState *s=RVHomeGet(list);
    UIView *view=touch.view;
    BOOL inlineVideo=NO;
    for (UIView *ancestor=view;ancestor && ancestor!=list;ancestor=ancestor.superview) {
        if (RVHomeWatchHost(ancestor) ||
            [ancestor isKindOfClass:NSClassFromString(@"YTElementsInlineMutedPlaybackView")]) {
            inlineVideo=YES;break;
        }
    }
    for (;view && view!=list;view=view.superview) {
        NSString *name=NSStringFromClass(view.class);
        if ([view isKindOfClass:UIControl.class] || [name containsString:@"Scrubber"] ||
            [name containsString:@"Button"] || [name containsString:@"ActionSheet"] ||
            [name containsString:@"PlaybackAudioIcon"]) { s.controlExclusions++;return NO; }
        if ([view isKindOfClass:UIScrollView.class]) {
            UIScrollView *nested=(UIScrollView *)view;
            UIEdgeInsets inset=nested.adjustedContentInset;
            if (nested.scrollEnabled && (nested.alwaysBounceHorizontal ||
                nested.contentSize.width+inset.left+inset.right>nested.bounds.size.width+1 ||
                nested.maximumZoomScale>nested.minimumZoomScale)) return NO;
        }
        if (!inlineVideo && ([name containsString:@"PlayerView"] || [name containsString:@"Overlay"])) return NO;
    }
    if (view!=list) return NO;
    if (inlineVideo) s.inlineTouches++;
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
- (void)pinch:(RVHomeSpanGesture *)gesture {
    UICollectionView *list=self.list;
    id owner=self.owner;
    if (!owner || !list || gesture!=self.recognizer || gesture.view!=list || !list.window) {
        self.armed=NO;RVHomeGestureEnded(list,NO);return;
    }
    UIGestureRecognizer *settings=objc_getAssociatedObject(list.window,RVGestureKey);
    if (settings.numberOfTouches>=3 || settings.state==UIGestureRecognizerStateBegan ||
        settings.state==UIGestureRecognizerStateChanged) { self.armed=NO;RVHomeGestureEnded(list,NO);return; }
    if (gesture.state==UIGestureRecognizerStateBegan) {
        if (self.pending) self.pending.interruptedSnaps++;
        [self.trackingLink invalidate];[self.commitLink invalidate];self.pending=nil;self.probe=nil;
        RVHomeState *state=RVHomeGet(list);
        state.pinchStarts++;state.recognitionMS=1000*(CACurrentMediaTime()-gesture.movementTime);
        state.firstPreviewMS=-1;state.planMS=-1;
        RVHomeEndPreview(state,NO);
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
            self.initialSpan=gesture.initialSpan;self.progress=0;
            [self samplePinch];
            state.lastInteractiveFraction=0;
            self.lastFrame=self.sampledAt-1./90;
            [self advanceAt:self.sampledAt force:YES touch:YES];
            CADisplayLink *link=[CADisplayLink displayLinkWithTarget:self selector:@selector(trackFrame:)];
            self.trackingLink=link;
            RVHomeStartFrames(link,list);
        }
        return;
    }
    if (!self.armed) return;
    if (gesture.state==UIGestureRecognizerStateChanged) {
        if (gesture.numberOfTouches>2 || self.generation!=RVHomeGeneration(owner) ||
            !CGSizeEqualToSize(self.size,list.bounds.size)) {
            self.armed=NO;RVHomeGestureEnded(list,NO);
        } else if (gesture.numberOfTouches==2) {
            [self samplePinch];
            [self advanceAt:self.sampledAt force:NO touch:YES];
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
    CGFloat span=gesture.span;
    CGFloat age=CACurrentMediaTime()-self.sampledAt;
    CGFloat travel=hcTravel(self.initialSpan,span,self.columns,self.maximum);
    CGFloat speed=self.initialSpan>0 ? self.spanVelocity/hcTravelDistance(self.initialSpan,travel<0) : 0;
    int next=hcRelease(self.columns,self.maximum,travel,speed,age);
    RVHomeState *state=RVHomeGet(list);
    state.releaseTravel=travel;state.releaseVelocity=age<=.09 ? speed : 0;state.snapTarget=next;
    if (next!=self.columns && fabs(travel)<.5) state.flicks++;
    if (next!=self.columns && RVHomeGet(list).preview.destination!=next) {
        CGFloat first=next>self.columns ? -.025 : .025;
        RVHomePreviewScale(list,hcPreviewScale(first),self.focus);
    }
    RVHomeGestureEnded(list,next!=self.columns);
    if (next!=self.columns && next>=1 && next<=self.maximum && state) {
        state.requests++;
        self.pending=state;self.destination=next;self.releaseY=list.contentOffset.y;self.retriedPreview=NO;
        self.deadline=CACurrentMediaTime()+.7;
        CADisplayLink *link=[CADisplayLink displayLinkWithTarget:self selector:@selector(commitFrame:)];
        self.commitLink=link;
        RVHomeStartFrames(link,list);
    }
}
@end

static void RVHomeAttachPinch(id owner,UICollectionView *list) {
    if (!NSThread.isMainThread || !owner || ![list isKindOfClass:UICollectionView.class]) return;
    RVHomePinchTarget *target=objc_getAssociatedObject(list,RVHomePinchKey);
    if (target && target.owner==owner && target.recognizer.view==list) return;
    if (target) {
        target.armed=NO;
        [target.trackingLink invalidate];
        [target.commitLink invalidate];
        RVHomeSpanGesture *old=target.recognizer;
        if (old.view==list) [list removeGestureRecognizer:old];
        objc_setAssociatedObject(list,RVHomePinchKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (!RVHomeEligible(owner,list)) return;
    target=[RVHomePinchTarget new];target.owner=owner;target.list=list;
    RVHomeSpanGesture *pinch=[[RVHomeSpanGesture alloc] initWithTarget:target action:@selector(pinch:)];
    pinch.delegate=target;pinch.delaysTouchesBegan=NO;pinch.delaysTouchesEnded=NO;
    target.recognizer=pinch;
    objc_setAssociatedObject(list,RVHomePinchKey,target,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [list addGestureRecognizer:pinch];
}
