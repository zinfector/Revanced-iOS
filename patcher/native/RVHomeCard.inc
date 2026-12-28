// SPDX-License-Identifier: MIT
// Style only mounted, validated Home tiles. Keep the original image node,
// its gesture handlers, the metadata and the overflow control in the cell.
#include "RVHomeCardOwner.inc"
static void RVHomeReleaseCaption(UICollectionViewCell *cell);
static BOOL RVHomeAttachText(UICollectionViewCell *cell,RVHomeCardStyle *card) {
    if (!card.title || !card.channel || !card.label.text.length || !card.byline.text.length ||
        CGRectIsEmpty(card.label.frame) || CGRectIsEmpty(card.byline.frame) ||
        !CGRectIntersectsRect(cell.bounds,card.label.frame) || !CGRectIntersectsRect(cell.bounds,card.byline.frame)) return NO;
    for (UILabel *text in @[card.label,card.byline]) {
        if (text.superview!=cell) [cell addSubview:text];
        text.hidden=NO;text.alpha=1;
        text.layer.zPosition=1;
    }
    if (card.label.superview!=cell || card.byline.superview!=cell) return NO;
    card.title.opacity=0;card.channel.opacity=0;
    return YES;
}
static void RVHomeClearCards(RVHomeState *state) {
    [CATransaction begin];[CATransaction setDisableActions:YES];
    for (UIView *node in state.inlineNodes.allObjects) RVHomeResetInline(node);
    [state.inlineNodes removeAllObjects];
    for (UICollectionViewCell *cell in state.styled.allObjects) RVHomeUnstyle(cell);
    [state.styled removeAllObjects];state.compactCards=0;
    [CATransaction commit];
}
static BOOL RVHomeDescends(CALayer *layer,CALayer *ancestor) {
    for (CALayer *p=layer;p;p=p.superlayer) if (p==ancestor) return YES;
    return NO;
}
// Look for the leading, square channel control next to the native title.
// Pick the outermost matching container so the touch surface travels too.
static CALayer *RVHomeControl(CALayer *root,CGFloat width,CGFloat y,BOOL rtl,BOOL menu) {
    NSMutableArray<CALayer *> *layers=[NSMutableArray arrayWithObject:root];
    for (NSUInteger i=0;i<layers.count;i++) {
        CALayer *p=layers[i];
        if (p.hidden || p.opacity<.05) continue;
        if (p!=root) {
            CGRect f=[root convertRect:p.bounds fromLayer:p];
            CGFloat leading=rtl ? width-CGRectGetMaxX(f) : f.origin.x;
            CGFloat trailing=width-leading-f.size.width/2;
            BOOL match=menu ?
                hcMenuCandidate(trailing,CGRectGetMidY(f),y,f.size.width,f.size.height) :
                (leading>=0 && leading<=21 && fabs(f.origin.y-y)<=9 && f.size.width>=26 &&
                 f.size.width<=46 && fabs(f.size.height-f.size.width)<=3);
            if (match && CATransform3DIsIdentity(p.transform) && (menu ||
                (fabs(p.anchorPoint.x-.5)<.01 && fabs(p.anchorPoint.y-.5)<.01))) return p;
        }
        for (CALayer *c in p.sublayers) if (layers.count<280) [layers addObject:c];
    }
    return nil;
}
static void RVHomeChannelText(RVHomeCardStyle *card,NSString *source) {
    if ([card.channelSource isEqual:source]) return;
    card.channelSource=source;
    NSString *text=[source stringByReplacingOccurrencesOfString:@"\uFFFC" withString:@" \u00b7 "];
    card.byline.text=[text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
static BOOL RVHomeStyleOne(RVHomeState *s,UICollectionViewCell *cell,id root) {
    CGSize size=cell.bounds.size;
    CGFloat w=size.width;
    if (RVHomeReclaim(root,cell)) s.reclaimedText++;
    RVHomeCardStyle *old=objc_getAssociatedObject(cell,&RVHomeCardKey);
    if (old && root && old.root==root && CGSizeEqualToSize(old.size,size) &&
        RVHomeLayerStyle(old.title)==old && RVHomeLayerStyle(old.channel)==old &&
        RVHomeDescends(old.title,cell.layer) && RVHomeDescends(old.avatar,cell.layer) && RVHomeDescends(old.channel,cell.layer) &&
        (!old.menu || (RVHomeDescends(old.menu,cell.layer) && CGAffineTransformEqualToTransform(old.menu.affineTransform,old.menuTransform))) &&
        CGAffineTransformEqualToTransform(old.avatar.affineTransform,old.moved)) {
        NSAttributedString *live=RVObject(old.titleNode,"attributedText");
        NSAttributedString *byline=RVObject(old.channelNode,"attributedText");
        if ([live isKindOfClass:NSAttributedString.class] && live.length && [byline isKindOfClass:NSAttributedString.class] && byline.length) {
            if ([old.label.text isEqual:live.string] && [old.channelSource isEqual:byline.string]) {
                if (old.label.superview!=cell || old.byline.superview!=cell) s.reattachedText++;
                if (RVHomeAttachText(cell,old)) return YES;
            }
        }
    }
    if (old) RVHomeUnstyle(cell);
    if (!root || w<111 || fabs(w-hcWidth(s.measure.width,s.measure.columns))>1.1) return NO;
    BOOL rtl=cell.effectiveUserInterfaceLayoutDirection==UIUserInterfaceLayoutDirectionRightToLeft;
    CGFloat thumb=w*9/16;
    id title=nil,channel=nil;
    CGRect tf=CGRectNull,cf=CGRectNull;
    for (id node in RVCommentTextNodes(root)) {
        if (!RVBool(node,"isNodeLoaded")) continue;
        CALayer *layer=RVObject(node,"layer");
        if (RVHomeReclaim(layer,cell)) s.reclaimedText++;
        if (![layer isKindOfClass:CALayer.class] || layer.hidden || layer.opacity<.05 ||
            !RVHomeDescends(layer,cell.layer)) continue;
        CGRect f=[cell.layer convertRect:layer.bounds fromLayer:layer];
        CGFloat lead=rtl ? w-CGRectGetMaxX(f) : f.origin.x;
        if (lead<30 || lead>72 || f.origin.y<thumb-2 || f.origin.y>thumb+95 || f.size.height<9) continue;
        NSAttributedString *text=RVObject(node,"attributedText");
        if (![text isKindOfClass:NSAttributedString.class] || !text.length) continue;
        if (f.origin.y<tf.origin.y) { channel=title;cf=tf;title=node;tf=f; }
        else if (f.origin.y>=tf.origin.y+12 && f.origin.y<cf.origin.y) { channel=node;cf=f; }
    }
    if (!title || !channel || tf.origin.y>thumb+32) { s.cardStage=@"text_geometry_unavailable";return NO; }
    CALayer *avatar=RVHomeControl(cell.layer,w,tf.origin.y,rtl,NO);
    if (!avatar) { s.cardStage=@"avatar_unavailable";return NO; }
    NSAttributedString *text=RVObject(title,"attributedText");
    CGFloat channelX=rtl ? w-CGRectGetMaxX(cf) : cf.origin.x;
    CALayer *menu=RVHomeControl(cell.layer,w,tf.origin.y,rtl,YES);
    if (menu==avatar || RVHomeDescends((CALayer *)RVObject(title,"layer"),menu)) menu=nil;
    HCMeta meta;
    if (!hcMetadata(w,tf.origin.y,channelX,cf.origin.y,cf.size.height,rtl,menu!=nil,&meta)) return NO;
    RVHomeCardStyle *card=[RVHomeCardStyle new];
    card.root=root;card.titleNode=title;card.title=RVObject(title,"layer");
    card.avatar=avatar;card.size=size;card.opacity=card.title.opacity;
    UILabel *label=[UILabel new];card.label=label;
    label.userInteractionEnabled=NO;label.isAccessibilityElement=NO;
    label.textAlignment=rtl ? NSTextAlignmentRight : NSTextAlignmentLeft;
    label.lineBreakMode=NSLineBreakByTruncatingTail;
    label.text=text.string;
    label.font=[UIFont systemFontOfSize:meta.font weight:UIFontWeightSemibold];
    label.numberOfLines=MAX(1,MIN(3,(NSInteger)floor((meta.title.h+1)/label.font.lineHeight)));
    id color=[text attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
    label.textColor=[color isKindOfClass:UIColor.class] ? color : UIColor.labelColor;
    CGFloat h=MIN(meta.title.h,ceil([label sizeThatFits:CGSizeMake(meta.title.w,CGFLOAT_MAX)].height));
    label.frame=CGRectMake(meta.title.x,meta.title.y,meta.title.w,h);
    NSAttributedString *line=RVObject(channel,"attributedText");
    if (![line isKindOfClass:NSAttributedString.class] || !line.length) return NO;
    card.channelNode=channel;card.channel=RVObject(channel,"layer");card.channelOpacity=card.channel.opacity;
    UILabel *byline=[UILabel new];card.byline=byline;
    byline.userInteractionEnabled=NO;byline.isAccessibilityElement=NO;
    byline.textAlignment=label.textAlignment;byline.lineBreakMode=NSLineBreakByTruncatingTail;
    byline.font=[UIFont systemFontOfSize:w<160 ? 10.5 : 11.5 weight:UIFontWeightRegular];
    byline.numberOfLines=cf.size.height>=24 ? 2 : 1;
    id tint=[line attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
    byline.textColor=[tint isKindOfClass:UIColor.class] ? tint : UIColor.secondaryLabelColor;
    RVHomeChannelText(card,line.string);
    CGFloat byHeight=ceil([byline sizeThatFits:CGSizeMake(meta.channel.w,CGFLOAT_MAX)].height);
    byline.frame=CGRectMake(meta.channel.x,meta.channel.y,meta.channel.w,MIN(meta.channel.h,byHeight));
    CGRect src=[cell.layer convertRect:avatar.bounds fromLayer:avatar];
    CGPoint dst=CGPointMake(meta.avatar.x+meta.avatar.w*.5,meta.avatar.y+meta.avatar.h*.5);
    CGPoint target=[avatar.superlayer convertPoint:dst fromLayer:cell.layer];
    CGFloat scale=meta.avatar.w/src.size.width;
    card.moved=CGAffineTransformMake(scale,0,0,scale,target.x-avatar.position.x,target.y-avatar.position.y);
    if (menu) {
        card.menu=menu;
        CGPoint center=[menu.superlayer convertPoint:CGPointMake(meta.menuX,meta.menuY) fromLayer:cell.layer];
        CGPoint original=[menu.superlayer convertPoint:CGPointMake(CGRectGetMidX(menu.bounds),CGRectGetMidY(menu.bounds))
                                             fromLayer:menu];
        card.menuTransform=CGAffineTransformMakeTranslation(center.x-original.x,center.y-original.y);
    }
    RVHomeBindStyle(cell,card);
    [s.styled addObject:cell];
    if (!RVHomeAttachText(cell,card)) { RVHomeUnstyle(cell);return NO; }
    avatar.affineTransform=card.moved;
    if (menu) menu.affineTransform=card.menuTransform;
    s.cardStage=menu ? @"channel_row_menu" : @"leading_avatar";return YES;
}
static void RVHomeStyleCards(RVHomeState *s) {
    UICollectionView *list=s.list;
    if (!s || s.styling || !NSThread.isMainThread || !list.window) return;
    if (!s.measure || !s.plan || s.dirty || s.busy || s.preview) return;
    s.styling=YES;
    [CATransaction begin];[CATransaction setDisableActions:YES];
    @try {
        for (UIView *node in s.inlineNodes.allObjects) RVHomeQueueInline(node);
        id map=RVObject(RVObject(list,"dataController"),"visibleMap");
        if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@")) return;
        if (!s.styled) s.styled=[NSHashTable weakObjectsHashTable];
        NSHashTable *keep=[NSHashTable weakObjectsHashTable];
        s.inspectedCards=0;s.compactCards=0;s.movedMenus=0;s.visibleTitles=0;
        NSArray *visible=list.visibleCells;
        // Undo detached bindings before looking for text in newly mounted cells.
        for (UICollectionViewCell *cell in s.styled.allObjects)
            if (![visible containsObject:cell]) { RVHomeUnstyle(cell);[s.styled removeObject:cell]; }
        NSMutableArray *missing=[NSMutableArray array];
        for (UICollectionViewCell *cell in visible) {
            NSIndexPath *path=[list indexPathForCell:cell];
            if (!path || [s.measure.roles[path] integerValue]!=HCVideo) continue;
            s.inspectedCards++;
            id root=RVCommentRow(map,path);
            if (RVHomeStyleOne(s,cell,root)) {
                [keep addObject:cell];s.compactCards++;
                RVHomeCardStyle *style=objc_getAssociatedObject(cell,&RVHomeCardKey);
                if (style.label.superview==cell && !style.label.hidden && style.label.text.length) s.visibleTitles++;
                if (style.menu) s.movedMenus++;
            } else [missing addObject:path];
        }
        for (UICollectionViewCell *cell in s.styled.allObjects)
            if (![keep containsObject:cell]) { RVHomeUnstyle(cell);[s.styled removeObject:cell]; }
        NSArray *paths=[missing sortedArrayUsingSelector:@selector(compare:)];
        if (![paths isEqual:s.retryPaths]) { s.retryPaths=paths;s.retryCount=0; }
        // A newly visible Texture node can publish its label layers after
        // the last scroll callback. Bound retries to the same missing paths.
        if (paths.count && !s.retryPending && s.retryCount<3) {
            s.retryPending=YES;
            int ms=(int[]){32,100,260}[s.retryCount++];
            __weak RVHomeState *weak=s;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,ms*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                RVHomeState *state=weak;state.retryPending=NO;
                if (state && state==RVHomeGet(state.list) && state.retryPaths.count) RVHomeStyleCards(state);
            });
        }
    } @catch (NSException *exception) { s.cardStage=@"card_layout_changed";RVHomeClearCards(s); }
    @finally { [CATransaction commit];s.styling=NO; }
}
static void RVHomeInstallCardLayout(void) {
    RVHook(@"_ASCollectionViewCell",@"didMoveToWindow",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(UICollectionViewCell *cell) {
            ((void(*)(id,SEL))original)(cell,sel);
            if (!cell.window && objc_getAssociatedObject(cell,&RVHomeCardKey)) {
                [CATransaction begin];[CATransaction setDisableActions:YES];
                RVHomeUnstyle(cell);[CATransaction commit];
            }
        };
    });
    // Texture can recycle a cell into a different surface before Home
    // receives the next layout callback. Release overrides on the old node.
    RVHook(@"_ASCollectionViewCell",@"prepareForReuse",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(UICollectionViewCell *cell) {
            RVHomeReleaseCaption(cell);
            if (objc_getAssociatedObject(cell,&RVHomeCardKey)) {
                [CATransaction begin];[CATransaction setDisableActions:YES];
                RVHomeUnstyle(cell);[CATransaction commit];
            }
            [cell.layer removeAnimationForKey:@"RVPort.Home.spread"];
            [cell.layer removeAnimationForKey:@"RVPort.Home.return"];
            ((void(*)(id,SEL))original)(cell,sel);
        };
    });
    RVHook(@"YTAsyncCollectionView",@"layoutSubviews",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(UICollectionView *list) {
            ((void(*)(id,SEL))original)(list,sel);
            RVHomeState *s=RVHomeGet(list);
            if (s && !s.styling && !s.busy && !s.preview) {
                if (s.measure) RVHomeStyleCards(s);
                for (UIView *box in s.inlineBoxes.allObjects) RVHomeQueueBox(box);
            }
        };
    });
}
