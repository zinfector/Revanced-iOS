// SPDX-License-Identifier: MIT
// The Elements speed sheet reads the current rate through YTPlayerBlockImpl.
// Its last preset may have a separate tap action outside the rate bridge.
static NSHashTable *RVSpeedPresetNodes;
static NSUInteger RVSpeedPresetGeneration;
static unsigned RVSpeedPresetReads,RVSpeedPresetMatches,RVSpeedPresetTaps;
static NSString *const RVSpeedPresetSource=@"revanced_three_x_preset";

@interface RVSpeedPresetButton : UIButton
@property(nonatomic,weak) id player;
@property(nonatomic,copy) NSString *video;
@property(nonatomic,weak) id targetNode;
@property(nonatomic) NSUInteger pendingEpoch;
@end
static __weak RVSpeedPresetButton *RVSpeedPresetControl;

static int RVSpeedNodeRate(id node) {
    id text=RVObject(node,"attributedText");
    return [text isKindOfClass:NSAttributedString.class] ? RVSpeedPresetRate([text string]) : 0;
}
static CALayer *RVSpeedLoadedLayer(id node) {
    if (!RVBool(node,"isNodeLoaded")) return nil;
    id layer=RVObject(node,"layer");
    return [layer isKindOfClass:CALayer.class] ? layer : nil;
}
static BOOL RVSpeedLayerVisible(CALayer *layer,CALayer *root) {
    for (CALayer *p=layer;p;p=p.superlayer) {
        if (p.hidden || p.opacity<.01f) return NO;
        if (p==root) return YES;
    }
    return NO;
}
static BOOL RVSpeedPresetOwner(id player,NSString *video) {
    return player && RVSpeedThreeXEnabled() && RVSpeedVisiblePlayer()==player && RVSpeedCurrent(player,video);
}
@implementation RVSpeedPresetButton
- (BOOL)stillAttached {
    CALayer *layer=RVSpeedLoadedLayer(self.targetNode);
    return self.window && RVSpeedPresetOwner(self.player,self.video) && RVSpeedNodeRate(self.targetNode)==300 &&
        RVSpeedLayerVisible(layer,self.superview.layer) &&
        CGRectContainsPoint(self.frame,[self.superview.layer convertPoint:CGPointMake(CGRectGetMidX(layer.bounds),CGRectGetMidY(layer.bounds)) fromLayer:layer]);
}
- (void)refreshRate {
    if (![self stillAttached]) { [self removeFromSuperview];return; }
    RVSpeedState *state=RVSpeedForPlayer(self.player);
    float rate=RVSpeedObserved(self.player);
    BOOL confirmed=RVSpeedThreeXConfirmed(rate);
    BOOL waiting=self.pendingEpoch && self.pendingEpoch==state.epoch && state.queueActive;
    BOOL failed=!confirmed && !waiting && self.pendingEpoch && self.pendingEpoch==state.epoch;
    NSString *title=confirmed ? @"✓ 3×" : waiting ? @"…" : @"3×";
    [self setTitle:title forState:UIControlStateNormal];
    self.backgroundColor=confirmed ? UIColor.labelColor : UIColor.tertiarySystemBackgroundColor;
    [self setTitleColor:confirmed ? UIColor.systemBackgroundColor : UIColor.labelColor forState:UIControlStateNormal];
    self.accessibilityTraits=UIAccessibilityTraitButton | (confirmed ? UIAccessibilityTraitSelected : 0);
    if (failed) {
        self.pendingEpoch=0;
        NSString *actual=isfinite(rate) ? [NSString stringWithFormat:@"%.3g× active",rate] : @"Unavailable";
        [self setTitle:actual forState:UIControlStateNormal];
        UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification,actual);
    }
}
- (void)chooseThreeX {
    id player=self.player;
    if (![self stillAttached] || !RVCan(player,"setPlaybackRate:",@"v@:f")) { [self removeFromSuperview];return; }
    RVSpeedPresetTaps++;
    RVSpeedChoose(player,3.f,nil,RVSpeedPresetSource);
    self.pendingEpoch=RVSpeedForPlayer(player).epoch;
    [self refreshRate];
    __weak RVSpeedPresetButton *button=self;
    for (NSNumber *delay in @[@120,@1100]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,delay.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        [button refreshRate];
    });
}
@end

static BOOL RVSpeedMountPreset(id player,NSString *video,UIWindow *window) {
    RVSpeedLabel labels[64];NSUInteger count=0;
    NSMutableArray *nodes=[NSMutableArray array];
    for (id node in RVSpeedPresetNodes.allObjects) {
        int rate=RVSpeedNodeRate(node);if (!rate) continue;
        CALayer *layer=RVSpeedLoadedLayer(node);
        if (!RVSpeedLayerVisible(layer,window.layer)) continue;
        CGRect rect=[window.layer convertRect:layer.bounds fromLayer:layer];
        if (CGRectIsEmpty(rect) || !CGRectIntersectsRect(rect,window.bounds)) continue;
        if (count==64) return NO;
        labels[count++]=(RVSpeedLabel){rate,rect};[nodes addObject:node];
    }
    for (NSUInteger i=0;i<count;i++) {
        CGRect frame=RVSpeedPresetFrame(labels,count,i);
        if (CGRectIsEmpty(frame) || !CGRectContainsRect(window.bounds,frame)) continue;
        // Mount alongside the chip, outside its own tap recognizer. Keep it
        // inside the sheet so it follows dismissals and drags.
        CALayer *layer=RVSpeedLoadedLayer(nodes[i]);
        UIView *host=nil;
        for (CALayer *p=layer.superlayer;p && p!=window.layer;p=p.superlayer) {
            UIView *view=(id)p.delegate;
            if (![view isKindOfClass:UIView.class] || view.layer!=p || !view.userInteractionEnabled) continue;
            CGRect bounds=[view convertRect:view.bounds toView:window];
            if (bounds.size.width>frame.size.width*1.5 && CGRectContainsRect(CGRectInset(bounds,-3,-3),frame) &&
                bounds.size.height<window.bounds.size.height*.9) {
                host=view;break;
            }
        }
        if (!host) continue;
        RVSpeedPresetButton *button=RVSpeedPresetControl;
        if (!button || button.targetNode!=nodes[i] || button.superview!=host || button.player!=player || ![button.video isEqual:video]) {
            [button removeFromSuperview];
            button=[[RVSpeedPresetButton alloc] initWithFrame:CGRectZero];
            button.accessibilityLabel=@"3× playback speed";
            button.accessibilityIdentifier=@"RVPort.speed.3x";
            button.layer.cornerRadius=16;
            button.titleLabel.font=[UIFont systemFontOfSize:13 weight:UIFontWeightSemibold];
            button.titleLabel.adjustsFontSizeToFitWidth=YES;
            [button addTarget:button action:@selector(chooseThreeX) forControlEvents:UIControlEventTouchUpInside];
            button.player=player;button.video=video;button.targetNode=nodes[i];
            [host addSubview:button];RVSpeedPresetControl=button;
        }
        button.frame=[host convertRect:frame fromView:window];
        [button refreshRate];
        if ([window hitTest:CGPointMake(CGRectGetMidX(frame),CGRectGetMidY(frame)) withEvent:nil]==button) {
            RVSpeedPresetMatches++;return YES;
        }
        [button removeFromSuperview];
    }
    return NO;
}
static void RVSpeedPresetRead(void) {
    if (!NSThread.isMainThread) { dispatch_async(dispatch_get_main_queue(),^{ RVSpeedPresetRead(); });return; }
    if (!RVSpeedThreeXEnabled()) return;
    id player=RVSpeedVisiblePlayer();if (!player) return;
    RVSpeedPresetReads++;
    NSUInteger generation=++RVSpeedPresetGeneration;
    __weak id weakPlayer=player;NSString *video=RVSpeedVideo(player);
    for (NSNumber *delay in @[@90,@320,@750]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,delay.longLongValue*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (generation!=RVSpeedPresetGeneration || !RVSpeedPresetOwner(weakPlayer,video)) return;
        UIWindow *window=[(UIViewController *)RVCurrentWatch viewIfLoaded].window;
        if (window && RVSpeedMountPreset(weakPlayer,video,window)) RVSpeedPresetGeneration++;
    });
}
static void RVInstallSpeedPreset(void) {
    // Keep weak references to numeric text only. No view-tree scan or
    // dependence on a specific template revision or device resolution.
    RVHook(@"ASTextNode",@"setAttributedText:",@"v@:@",NO,^id(IMP original,SEL sel) {
        return ^(id node,NSAttributedString *text) {
            ((void(*)(id,SEL,id))original)(node,sel,text);
            if (![text isKindOfClass:NSAttributedString.class] || text.length>16 || !RVSpeedPresetRate(text.string)) return;
            __weak id weakNode=node;
            dispatch_async(dispatch_get_main_queue(),^{
                id current=weakNode;if (!current || !RVSpeedThreeXEnabled()) return;
                if (!RVSpeedPresetNodes) RVSpeedPresetNodes=[NSHashTable weakObjectsHashTable];
                [RVSpeedPresetNodes addObject:current];
            });
        };
    });
}
