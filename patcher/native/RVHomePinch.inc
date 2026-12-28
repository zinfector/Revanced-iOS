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
@end

@implementation RVHomePinchTarget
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
    return view==list;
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
        if (self.armed) RVHomePreviewScale(list,gesture.scale,self.focus);
        return;
    }
    if (!self.armed) return;
    if (gesture.state==UIGestureRecognizerStateChanged) {
        if (gesture.numberOfTouches>2 || self.generation!=RVHomeGeneration(owner) ||
            !CGSizeEqualToSize(self.size,list.bounds.size)) {
            self.armed=NO;RVHomeGestureEnded(list,NO);
        } else RVHomePreviewScale(list,gesture.scale,self.focus);
        return;
    }
    self.armed=NO;
    if (gesture.state!=UIGestureRecognizerStateEnded || !RVHomeEligible(owner,list) ||
        !CGSizeEqualToSize(self.size,list.bounds.size) || !CGRectContainsPoint(list.bounds,self.focus) ||
        self.columns!=RVHomeColumns(list) || self.maximum!=RVHomeMaxColumns(list) ||
        self.generation!=[(RVAdDisplayState *)objc_getAssociatedObject(owner,RVAdDisplayKey) generation]) {
        RVHomeGestureEnded(list,NO);return;
    }
    int next=hcSnap(self.columns,self.maximum,gesture.scale,1);
    if (next!=self.columns) RVHomePreviewScale(list,gesture.scale,self.focus);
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
