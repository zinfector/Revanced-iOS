// SPDX-License-Identifier: MIT
// Exercise the production classifier, controller hooks and node observation
// with a reusable view and a shared empty renderer on a Foundation host.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>

static BOOL feed=YES, diagnostics=YES;
static BOOL RVEnabled(NSString *key) {
    return [key isEqual:@"feed_ads"] ? feed : [key isEqual:@"diagnostics"] && diagnostics;
}
static void RVLog(NSString *message) {}
#import "../native/RVRuntime.inc"
#define RVAdHook RVHook
#define RVAdResolve RVCan
#define RVAdResolvedObject RVObject
static BOOL RVAdIsClass(id x, NSString *name) { return [x isKindOfClass:NSClassFromString(name)]; }

@interface UIView : NSObject
@property(nonatomic,getter=isHidden) BOOL hidden;
@property(nonatomic) CGRect bounds;
@property(nonatomic) CGFloat alpha;
@property(nonatomic,weak) UIView *window;
@end
@implementation UIView
- (CGRect)convertRect:(CGRect)rect toView:(UIView *)view { return rect; }
@end
@interface UIViewController : NSObject
@property(nonatomic,strong) UIView *viewIfLoaded;
@property(nonatomic,weak) UIViewController *parentViewController, *presentedViewController, *navigationController, *visibleViewController;
@property(nonatomic,strong) NSArray *viewControllers;
@property(nonatomic) BOOL isBeingDismissed;
@end
@implementation UIViewController @end
@interface TestNode : NSObject
@property(nonatomic,strong) UIView *view;
@property(nonatomic) bool isNodeLoaded, isLayerBacked;
@end
@implementation TestNode @end

// Only the nested accessors used by RVAdStructuralElement are needed here.
@interface TestLogging : NSObject
@property(nonatomic) int type;
@end
@implementation TestLogging
- (bool)hasAdLoggingData { return true; }
- (bool)hasAdSlotLoggingData { return true; }
- (bool)hasAdLayoutLoggingData { return true; }
- (bool)hasSlotData { return true; }
- (id)adLoggingData { return self; }
- (id)adSlotLoggingData { return self; }
- (id)slotData { return self; }
@end
@interface YTIElementRenderer : NSObject <NSCopying>
@property(nonatomic,strong) TestLogging *compatibilityOptions;
@end
@implementation YTIElementRenderer
+ (instancetype)forSlot:(int)slot {
    YTIElementRenderer *entry=[self new];
    entry.compatibilityOptions=[TestLogging new];entry.compatibilityOptions.type=slot;
    return entry;
}
+ (instancetype)emptyCellElementRenderer {
    static YTIElementRenderer *blank;
    if (!blank) blank=[self new];
    return blank;
}
- (id)copyWithZone:(NSZone *)zone {
    YTIElementRenderer *copy=[YTIElementRenderer new];copy.compatibilityOptions=self.compatibilityOptions;
    return copy;
}
@end
@interface YTIItemSectionSupportedRenderers : NSObject <NSCopying>
@property(nonatomic,strong) id elementRenderer;
@end
@implementation YTIItemSectionSupportedRenderers
- (bool)hasElementRenderer { return self.elementRenderer!=nil; }
- (id)copyWithZone:(NSZone *)zone {
    YTIItemSectionSupportedRenderers *copy=[YTIItemSectionSupportedRenderers new];
    copy.elementRenderer=self.elementRenderer;
    return copy;
}
@end
@interface YTElementsCellController : NSObject
@property(nonatomic,strong) id elementEntry;
@property(nonatomic) NSUInteger layouts,updates;
@end
@implementation YTElementsCellController
- (instancetype)initWithEntry:(id)entry parentResponder:(id)owner {
    if ((self=[super init])) _elementEntry=entry;
    return self;
}
- (CGSize)viewSizeThatFits:(CGSize)size { self.layouts++;return size; }
- (void)updateView:(id)view { self.updates++; }
@end

#import "../native/RVAdDisplayDiagnostics.inc"
#import "../native/RVAdElements.inc"

@interface TestFeedSection : NSObject
@property(nonatomic,strong) NSArray *entries;
@end
@implementation TestFeedSection
- (NSInteger)numberOfItems { return (NSInteger)self.entries.count; }
- (id)viewModel { return self; }
- (id)entryAtIndex:(NSUInteger)index { return self.entries[index]; }
@end

@interface YTCollectionViewController : NSObject
@property(nonatomic,strong) NSArray *sectionControllers;
@property(nonatomic) NSUInteger measurements;
@end
@implementation YTCollectionViewController
- (RVAdSizeRange)collectionNode:(id)node constrainedSizeForItemAtIndexPath:(NSIndexPath *)path {
    self.measurements++;
    return (RVAdSizeRange){{320,10},{440,CGFLOAT_MAX}};
}
@end
@interface YTAppCollectionViewController : YTCollectionViewController @end
@implementation YTAppCollectionViewController @end

static void testPlaceholderLayout(id marked,id ordinary) {
    TestFeedSection *section=[TestFeedSection new];
    section.entries=@[ordinary,marked,[YTIElementRenderer emptyCellElementRenderer]];
    YTAppCollectionViewController *owner=[YTAppCollectionViewController new];
    owner.sectionControllers=@[section];
    for (NSUInteger i=0;i<4;i++) {
        NSUInteger indices[]={0,i};
        NSIndexPath *path=[NSIndexPath indexPathWithIndexes:indices length:2];
        RVAdSizeRange r=[owner collectionNode:nil constrainedSizeForItemAtIndexPath:path];
        assert(r.min.width==320 && r.max.width==440);
        if (i==1) { assert(r.min.height==1 && r.max.height==1); }
        else { assert(r.min.height==10 && r.max.height==CGFLOAT_MAX); }
    }
    assert(owner.measurements==4);
    RVAdSizeRange r={{320,0},{320,400}};
    feed=NO;assert(RVAdPlaceholderRange(r,section,1).max.height==400);
    feed=YES;diagnostics=NO;assert(RVAdPlaceholderRange(r,section,1).max.height==1);
    diagnostics=YES;section.entries=@[ordinary,ordinary];
    assert(RVAdPlaceholderRange(r,section,1).max.height==400);
}

int main(void) {
    @autoreleasepool {
        RVInstallStructuralAdCells();
        NSObject *owner=[NSObject new];
        YTIElementRenderer *ordinary=[YTIElementRenderer new], *ad=[YTIElementRenderer forSlot:25];
        for (int slot=1;slot<=30;slot++) {
            YTIElementRenderer *entry=[YTIElementRenderer forSlot:slot];
            bool reject=(slot==2 || slot==6 || slot==9 || slot==12 || slot==13 || slot==25);
            assert((RVAdEmptyElementRoot(entry,nil,@"test")!=entry)==reject);
        }
        assert(RVAdEmptyElementRoot(ordinary,nil,@"test")==ordinary);
        YTIItemSectionSupportedRenderers *wrapped=[YTIItemSectionSupportedRenderers new];
        wrapped.elementRenderer=ad;
        id result=RVAdEmptyElementRoot(wrapped,nil,@"test");
        assert(result!=wrapped && wrapped.elementRenderer==ad && RVAdIsReplacement(result));
        testPlaceholderLayout(result,ordinary);
        assert(!RVAdIsReplacement([YTIElementRenderer emptyCellElementRenderer]));
        assert(RVAdEmptyElementRoot(result,nil,@"test")==result);

        // The section still owns the original ad after controller initialization.
        YTElementsCellController *controller=[[YTElementsCellController alloc] initWithEntry:ad parentResponder:owner];
        assert(controller.elementEntry!=ad && RVAdIsReplacement(controller.elementEntry));
        BOOL blocked=NO;
        id factoryInput=RVAdFactoryEntry(ad,controller,nil,&blocked);
        assert(blocked && factoryInput!=ad && RVAdIsReplacement(factoryInput));
        assert(RVAdFactoryEntry(factoryInput,controller,nil,&blocked)==factoryInput && blocked);
        assert(!RVAdIsReplacement(ad) && ad.compatibilityOptions.type==25);
        CGSize size=CGSizeMake(300,350);
        assert([controller viewSizeThatFits:size].height==0);
        UIView *view=[UIView new];
        [controller updateView:view];assert(view.hidden);
        feed=NO;
        assert(RVAdFactoryEntry(ad,controller,nil,&blocked)==ad && !blocked);
        assert([controller viewSizeThatFits:size].height==350);
        assert(RVAdEmptyElementRoot(ad,nil,@"test")==ad);
        [controller updateView:view];assert(!view.hidden);
        feed=YES;
        [controller updateView:view];assert(view.hidden);
        controller.elementEntry=ordinary;
        assert(RVAdFactoryEntry(ordinary,controller,nil,&blocked)==ordinary && !blocked);
        [controller updateView:view];assert(!view.hidden);
        assert([controller viewSizeThatFits:size].height==350);
        assert(controller.layouts==3 && controller.updates==4);
        assert(!objc_getAssociatedObject(controller,RVAdControllerEntryKey));

        TestNode *node=[TestNode new];
        node.view=view;view.alpha=1;
        assert([RVDisplayNodeLayout(node) isEqual:@"unloaded"]);
        node.isNodeLoaded=true;
        assert([RVDisplayNodeLayout(node) isEqual:@"unattached"]);
        view.window=view;
        assert([RVDisplayNodeLayout(node) isEqual:@"zero_height"]);
        view.bounds=CGRectMake(0,0,300,350);
        assert([RVDisplayNodeLayout(node) isEqual:@"onscreen_with_height"]);
        view.hidden=YES;
        assert([RVDisplayNodeLayout(node) isEqual:@"hidden_with_height"]);
        __block NSUInteger calls=0;
        id (^make)(void)=^id{ calls++;return node; };
        id (^observed)(void)=RVDisplayObserveAdFactory(make,nil);
        assert(!calls && observed()==node && calls==1);
        assert(!RVDisplayObserveAdFactory(nil,nil));
        for (int i=0;i<40;i++) RVDisplayObserveAdFactory(nil,nil);
        assert([RVDisplayReport()[@"elements_factory_history"] count]==32);
        diagnostics=NO;
        assert(RVDisplayObserveAdFactory(make,nil)==make);
        puts("feed ad checks passed");
    }
    return 0;
}
