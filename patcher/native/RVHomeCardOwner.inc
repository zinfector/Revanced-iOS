// SPDX-License-Identifier: MIT
// Texture can move a node and its layers to a new collection cell without
// the previous cell being reused first. Keep the undo record on both sides.
static char RVHomeCardKey,RVHomeLayerKey;
@interface RVHomeCardStyle : NSObject
@property(nonatomic,weak) id root,titleNode,channelNode;
@property(nonatomic,weak) UICollectionViewCell *cell;
@property(nonatomic,weak) CALayer *avatar,*title,*channel,*menu;
@property(nonatomic,strong) UILabel *label,*byline;
@property(nonatomic,copy) NSString *channelSource;
@property(nonatomic) CGSize size;
@property(nonatomic) float opacity,channelOpacity;
@property(nonatomic) CGAffineTransform moved,menuTransform;
@end
@implementation RVHomeCardStyle @end

static RVHomeCardStyle *RVHomeLayerStyle(id object) {
    return object ? objc_getAssociatedObject(object,&RVHomeLayerKey) : nil;
}
static void RVHomeRestoreStyle(RVHomeCardStyle *card) {
    if (!card) return;
    CALayer *title=card.title,*channel=card.channel,*avatar=card.avatar,*menu=card.menu;
    if (RVHomeLayerStyle(title)==card && title.opacity==0) title.opacity=card.opacity;
    if (RVHomeLayerStyle(channel)==card && channel.opacity==0) channel.opacity=card.channelOpacity;
    if (RVHomeLayerStyle(avatar)==card && CGAffineTransformEqualToTransform(avatar.affineTransform,card.moved))
        avatar.affineTransform=CGAffineTransformIdentity;
    if (RVHomeLayerStyle(menu)==card && CGAffineTransformEqualToTransform(menu.affineTransform,card.menuTransform))
        menu.affineTransform=CGAffineTransformIdentity;
    [card.label removeFromSuperview];[card.byline removeFromSuperview];
    UICollectionViewCell *cell=card.cell;
    if (cell && objc_getAssociatedObject(cell,&RVHomeCardKey)==card)
        objc_setAssociatedObject(cell,&RVHomeCardKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    id layers[]={card.root,title,channel,avatar,menu};
    for (int i=0;i<5;i++) if (RVHomeLayerStyle(layers[i])==card)
        objc_setAssociatedObject(layers[i],&RVHomeLayerKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void RVHomeUnstyle(UICollectionViewCell *cell) {
    RVHomeRestoreStyle(objc_getAssociatedObject(cell,&RVHomeCardKey));
}
static void RVHomeBindStyle(UICollectionViewCell *cell,RVHomeCardStyle *card) {
    card.cell=cell;
    id layers[]={card.root,card.title,card.channel,card.avatar,card.menu};
    for (int i=0;i<5;i++) if (layers[i]) {
        RVHomeCardStyle *old=RVHomeLayerStyle(layers[i]);
        if (old && old!=card) RVHomeRestoreStyle(old);
        objc_setAssociatedObject(layers[i],&RVHomeLayerKey,card,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    objc_setAssociatedObject(cell,&RVHomeCardKey,card,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static BOOL RVHomeReclaim(id node,UICollectionViewCell *cell) {
    RVHomeCardStyle *previous=RVHomeLayerStyle(node);
    if (!previous || (previous.cell==cell && objc_getAssociatedObject(cell,&RVHomeCardKey)==previous)) return NO;
    RVHomeRestoreStyle(previous);
    return YES;
}
