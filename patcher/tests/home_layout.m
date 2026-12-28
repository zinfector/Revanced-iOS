// SPDX-License-Identifier: MIT
// Drive the real layout overrides through Objective-C dispatch on macOS.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <assert.h>
#include <stdio.h>
#include "../native/RVHomeGeometry.h"
static void RVLog(NSString *s) {}
#include "../native/RVRuntime.inc"

@interface UICollectionViewCell : NSObject @end
@implementation UICollectionViewCell @end
@interface CALayer : NSObject
@property(nonatomic) float opacity;
@property(nonatomic) CGAffineTransform affineTransform;
@end
@implementation CALayer @end
@interface UILabel : NSObject
@property(nonatomic) BOOL removed;
@end
@implementation UILabel
- (void)removeFromSuperview { self.removed=YES; }
@end
#include "../native/RVHomeCardOwner.inc"

static void checkReuse(void) {
    NSObject *node=[NSObject new];
    UICollectionViewCell *first=[UICollectionViewCell new],*second=[UICollectionViewCell new];
    CALayer *title=[CALayer new],*channel=[CALayer new],*icon=[CALayer new];
    RVHomeCardStyle *a=[RVHomeCardStyle new];
    a.root=node;a.title=title;a.channel=channel;a.avatar=icon;
    a.label=[UILabel new];a.byline=[UILabel new];
    a.opacity=1;a.channelOpacity=.8f;
    a.moved=CGAffineTransformMakeScale(.5,.5);icon.affineTransform=a.moved;
    RVHomeBindStyle(first,a);
    assert(!RVHomeReclaim(node,first));
    assert(RVHomeReclaim(node,second));
    assert(a.label.removed && a.byline.removed && title.opacity==1 && channel.opacity==.8f);
    assert(CGAffineTransformIsIdentity(icon.affineTransform) && !RVHomeLayerStyle(title));
    RVHomeCardStyle *b=[RVHomeCardStyle new];b.root=node;b.title=title;b.opacity=1;
    RVHomeBindStyle(second,b);title.opacity=0;
    RVHomeRestoreStyle(a);
    assert(title.opacity==0 && RVHomeLayerStyle(title)==b);
    // Cell destruction without prepareForReuse must leave enough information
    // on the native layer for the next cell to recover its text.
    second=nil;
    assert(RVHomeReclaim(title,first) && title.opacity==1 && !RVHomeLayerStyle(node));
    RVHomeBindStyle(first,a);title.opacity=.7f;
    RVHomeUnstyle(first);assert(title.opacity==.7f);
}

enum { UICollectionElementCategoryCell=0, UIUserInterfaceLayoutDirectionRightToLeft=1 };
@interface UICollectionView : NSObject
@property(nonatomic) NSInteger effectiveUserInterfaceLayoutDirection;
@end
@implementation UICollectionView @end
@interface UICollectionViewLayoutAttributes : NSObject <NSCopying>
@property(nonatomic) CGRect frame;
@property(nonatomic,copy) NSIndexPath *indexPath;
@property(nonatomic,copy) NSString *representedElementKind;
@property(nonatomic) NSInteger representedElementCategory;
@end
@implementation UICollectionViewLayoutAttributes
- (id)copyWithZone:(NSZone *)zone {
    UICollectionViewLayoutAttributes *a=[UICollectionViewLayoutAttributes new];
    a.frame=self.frame;a.indexPath=self.indexPath;a.representedElementKind=self.representedElementKind;
    a.representedElementCategory=self.representedElementCategory;return a;
}
@end
@interface UICollectionViewLayout : NSObject
@property(nonatomic,strong) NSArray *source;
@end
@implementation UICollectionViewLayout
- (CGSize)collectionViewContentSize { return CGSizeMake(440,600); }
- (void)prepareLayout {}
- (NSArray *)layoutAttributesForElementsInRect:(CGRect)rect { return self.source; }
- (id)layoutAttributesForItemAtIndexPath:(NSIndexPath *)path { return nil; }
- (id)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path { return nil; }
- (id)layoutAttributesForDecorationViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path { return nil; }
- (double)bottomYForIndexPath:(NSIndexPath *)path { return -1; }
@end
@interface YTTopAlignGridCollectionViewLayout : UICollectionViewLayout @end
@implementation YTTopAlignGridCollectionViewLayout @end
@interface RVHomeMeasure : NSObject
@property(nonatomic,copy) NSDictionary *roles;
@property(nonatomic,copy) NSDictionary *heights;
@property(nonatomic) CGFloat width;
@property(nonatomic) int columns;
@property(nonatomic) NSUInteger videos;
@end
@implementation RVHomeMeasure @end
@interface RVHomePlan : NSObject
@property(nonatomic,copy) NSArray<UICollectionViewLayoutAttributes *> *all;
@property(nonatomic,copy) NSDictionary *cells;
@property(nonatomic) CGSize size;
@property(nonatomic) NSUInteger pairs;
@end
@implementation RVHomePlan @end
@interface RVHomeState : NSObject
@property(nonatomic,strong) id owner;
@property(nonatomic,strong) UICollectionView *list;
@property(nonatomic,strong) UICollectionViewLayout *layout;
@property(nonatomic,strong) RVHomeMeasure *measure;
@property(nonatomic,strong) RVHomePlan *plan;
@property(nonatomic,copy) NSDictionary *mounts;
@property(nonatomic,copy) NSString *stage,*projection;
@property(nonatomic) BOOL busy,checking,dirty;
@end
@implementation RVHomeState @end
static RVHomeState *state;
static RVHomeState *RVHomeGet(id layout) { return state.layout==layout ? state : nil; }
static CGFloat RVHomeWidth(UICollectionView *list) { return 440; }
static void RVHomeVerify(RVHomeState *s) { s.checking=YES; }
#include "../native/RVHomeLayout.inc"

static UICollectionViewLayoutAttributes *cell(NSUInteger section,CGFloat y,CGFloat w,CGFloat h) {
    UICollectionViewLayoutAttributes *a=[UICollectionViewLayoutAttributes new];
    NSUInteger path[]={section,0};a.indexPath=[NSIndexPath indexPathWithIndexes:path length:2];
    a.frame=CGRectMake(0,y,w,h);return a;
}
int main(void) {
    @autoreleasepool {
        checkReuse();
        assert(RVHomeInstallLayout());
        YTTopAlignGridCollectionViewLayout *layout=[YTTopAlignGridCollectionViewLayout new];
        state=[RVHomeState new];state.owner=[NSObject new];state.list=[UICollectionView new];state.layout=layout;
        UICollectionViewLayoutAttributes *a=cell(10,0,208,160),*b=cell(13,169,208,200);
        UICollectionViewLayoutAttributes *ad=cell(11,160,440,1),*space=cell(12,161,440,8);
        UICollectionViewLayoutAttributes *shelf=cell(14,369,440,150),*footer=cell(15,519,440,81);
        footer.representedElementCategory=1;footer.representedElementKind=@"footer";
        layout.source=@[b,space,ad,a,shelf,footer];
        [layout prepareLayout];assert(layout.collectionViewContentSize.height==600);
        RVHomeMeasure *m=[RVHomeMeasure new];m.width=440;m.columns=2;m.videos=2;
        m.roles=@{a.indexPath:@(HCVideo),b.indexPath:@(HCVideo),ad.indexPath:@(HCPlaceholder)};
        state.measure=m;[layout prepareLayout];
        assert(state.plan.pairs==1 && state.plan.cells.count==5 && !state.busy);
        assert(layout.collectionViewContentSize.height==439);
        assert([layout bottomYForIndexPath:b.indexPath]==200);
        NSArray *visible=[layout layoutAttributesForElementsInRect:CGRectMake(0,0,440,120)];
        assert(visible.count==2);
        UICollectionViewLayoutAttributes *tile=[layout layoutAttributesForItemAtIndexPath:b.indexPath];
        assert(CGRectEqualToRect(tile.frame,CGRectMake(224,0,208,200)));
        tile.frame=CGRectZero;
        assert([layout bottomYForIndexPath:b.indexPath]==200 && b.frame.origin.y==169);
        UICollectionViewLayoutAttributes *tail=[layout layoutAttributesForSupplementaryViewOfKind:@"footer" atIndexPath:footer.indexPath];
        assert(tail.frame.origin.y==358 && tail.frame.size.height==81);
        state.list.effectiveUserInterfaceLayoutDirection=1;[layout prepareLayout];
        tile=[layout layoutAttributesForItemAtIndexPath:b.indexPath];
        assert(tile.frame.origin.x==8);
        a.frame=CGRectMake(0,0,440,160);[layout prepareLayout];
        assert(state.plan && layout.collectionViewContentSize.height==439);
        state.dirty=YES;[layout prepareLayout];
        assert(!state.plan && layout.collectionViewContentSize.height==600);
        state.dirty=NO;[layout prepareLayout];assert(state.checking);
        state.measure=nil;[layout prepareLayout];
        assert([layout bottomYForIndexPath:b.indexPath]==-1);
        state.list.effectiveUserInterfaceLayoutDirection=0;
        UICollectionViewLayoutAttributes *left=cell(1,0,136,170),*middle=cell(2,170,136,190),*right=cell(3,360,136,180);
        m.columns=3;m.videos=3;
        m.roles=@{left.indexPath:@(HCVideo),middle.indexPath:@(HCVideo),right.indexPath:@(HCVideo)};
        state.measure=m;layout.source=@[right,left,middle];[layout prepareLayout];
        assert(state.plan.pairs==2);
        tile=[layout layoutAttributesForItemAtIndexPath:right.indexPath];
        assert(CGRectEqualToRect(tile.frame,CGRectMake(296,0,136,180)));
        left.frame=CGRectMake(0,0,208,170);[layout prepareLayout];
        assert(state.plan.pairs==2);
        layout.source=@[left,middle];[layout prepareLayout];assert(!state.plan);
        // The first visible index can be the second or third member of a
        // row. Predict from all attributes, including offscreen sections.
        state.measure=nil;state.plan=nil;
        NSMutableArray *wide=[NSMutableArray array],*narrow=[NSMutableArray array];
        NSMutableDictionary *roles=[NSMutableDictionary dictionary];
        CGFloat y=0,z=0;
        for (NSUInteger i=0;i<12;i++) {
            if (i==6) { y+=16;z+=16; }
            UICollectionViewLayoutAttributes *source=cell(i*2,y,440,343.6666666667);
            roles[source.indexPath]=@(HCVideo);
            [wide addObject:source];[narrow addObject:cell(i*2,z,136,188.3333333333)];
            y+=source.frame.size.height;z+=188.3333333333;
            [wide addObject:cell(i*2+1,y,440,8)];[narrow addObject:cell(i*2+1,z,440,8)];
            y+=8;z+=8;
        }
        m.roles=roles;m.videos=12;m.columns=3;
        RVHomePlan *ahead=RVHomeProject(state,m,wide,CGSizeMake(440,y),YES);
        RVHomePlan *settled=RVHomeProject(state,m,narrow,CGSizeMake(440,z),NO);
        assert(ahead.cells.count==24 && ahead.pairs==8 && settled.pairs==8);
        for (NSIndexPath *key in settled.cells) {
            CGRect x=[ahead.cells[key] frame],expected=[settled.cells[key] frame];
            assert(x.origin.x==expected.origin.x && fabs(x.origin.y-expected.origin.y)<.001);
        }
        // A width-specific action band pushes every later row down.
        UICollectionViewLayoutAttributes *extra=wide[2],*nextRow=wide[6];
        m.heights=@{extra.indexPath:@(188.3333333333+44)};
        RVHomePlan *taller=RVHomeProject(state,m,wide,CGSizeMake(440,y),YES);
        assert(fabs([taller.cells[nextRow.indexPath] frame].origin.y-
                    [ahead.cells[nextRow.indexPath] frame].origin.y-44)<.001);
        UICollectionViewLayoutAttributes *off=wide[16],*stage=[off copy];
        stage.frame=CGRectMake(0,50,440,343);
        layout.source=wide;state.mounts=@{off.indexPath:stage};
        UICollectionViewLayoutAttributes *staged=[layout layoutAttributesForItemAtIndexPath:off.indexPath];
        assert(staged.frame.origin.y==50);
        NSUInteger hits=0;
        for (UICollectionViewLayoutAttributes *item in [layout layoutAttributesForElementsInRect:CGRectMake(0,0,440,400)])
            if ([item.indexPath isEqual:off.indexPath]) { hits++;assert(item.frame.origin.y==50); }
        assert(hits==1 && off.frame.origin.y>2000);
        state.mounts=nil;
        assert(![layout layoutAttributesForItemAtIndexPath:off.indexPath]);
        puts("Home layout dispatch, frame consistency, RTL and rollback checks passed");
    }
    return 0;
}
