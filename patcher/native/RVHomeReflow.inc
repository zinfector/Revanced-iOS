// SPDX-License-Identifier: MIT
// Keep the real thumbnail/player at 16:9 during a pinch. Only that portion
// of the cell is transformed. Text lives on the unscaled collection plane.
// Keep native overlay contents live (including the changing time). Only
// animate the outermost matching wrapper, never both the badge and its text.
static char RVHomeOverlaysKey;
@interface RVHomeOverlay : NSObject
@property(nonatomic,weak) CALayer *layer;
@property(nonatomic) HCFrame rect;
@property(nonatomic) HCOverlay kind;
@end
@implementation RVHomeOverlay @end
static HCFrame RVHomeRect(CGRect r) { return (HCFrame){r.origin.x,r.origin.y,r.size.width,r.size.height}; }
static CGRect RVHomeCGRect(HCFrame f) { return CGRectMake(f.x,f.y,f.w,f.h); }
// Write the transform directly with implicit animations disabled. A paused
// animation can be coalesced or discarded without ever reaching the display.
static char RVHomeTransformKey;
@interface RVHomeTransform : NSObject
@property(nonatomic) CATransform3D original,applied;
@end
@implementation RVHomeTransform @end
static void RVHomeDrive(CALayer *layer,CATransform3D t) {
    RVHomeTransform *record=objc_getAssociatedObject(layer,&RVHomeTransformKey);
    if (!record) {
        record=[RVHomeTransform new];record.original=layer.transform;
        objc_setAssociatedObject(layer,&RVHomeTransformKey,record,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    record.applied=t;
    if (!CATransform3DEqualToTransform(layer.transform,t)) layer.transform=t;
}
static void RVHomeResetTransform(CALayer *layer) {
    RVHomeTransform *record=objc_getAssociatedObject(layer,&RVHomeTransformKey);
    if (!record) return;
    if (CATransform3DEqualToTransform(layer.transform,record.applied)) layer.transform=record.original;
    objc_setAssociatedObject(layer,&RVHomeTransformKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static NSArray *RVHomeFindOverlays(UICollectionViewCell *cell) {
    CALayer *root=cell.layer;
    Class inlineControls=NSClassFromString(@"YTInlineMutedPlaybackPlayerOverlayView");
    NSMutableArray *hits=[NSMutableArray array];
    NSMutableArray<CALayer *> *queue=[NSMutableArray arrayWithObject:root];
    CGFloat w=cell.bounds.size.width;
    for (NSUInteger i=0;i<queue.count;i++) {
        CALayer *p=queue[i];
        if (p!=root) {
            if (p.hidden || p.opacity<.05 || !CATransform3DIsIdentity(p.transform)) continue;
            // Inline controls and captions move with the video during a pinch.
            if ([p.delegate isKindOfClass:inlineControls]) continue;
            HCFrame r=RVHomeRect([root convertRect:p.bounds fromLayer:p]);
            if (r.y>=w*.5625) continue;
            HCOverlay kind=hcOverlayKind(w,r);
            if (kind!=HCFree) {
                RVHomeOverlay *a=[RVHomeOverlay new];a.layer=p;a.rect=r;a.kind=kind;
                [hits addObject:a];continue;
            }
        }
        if (!CATransform3DIsIdentity(p.sublayerTransform)) continue;
        for (CALayer *child in p.sublayers) if (queue.count<320) [queue addObject:child];
    }
    objc_setAssociatedObject(cell,&RVHomeOverlaysKey,hits,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return hits;
}
static NSUInteger RVHomeAnchorOverlays(UICollectionViewCell *cell,CGFloat width,CGFloat dest) {
    NSArray *overlays=objc_getAssociatedObject(cell,&RVHomeOverlaysKey) ?: RVHomeFindOverlays(cell);
    NSUInteger count=0;
    for (RVHomeOverlay *overlay in overlays) {
        CALayer *p=overlay.layer;
        if (!p || !RVHomeDescends(p,cell.layer)) continue;
        HCFrame t=hcOverlayTransform(width,dest,overlay.rect,overlay.kind,p.anchorPoint.x,p.anchorPoint.y);
        CATransform3D transform=CATransform3DMakeScale(t.w,t.h,1);
        transform.m41=t.x;transform.m42=t.y;
        RVHomeDrive(p,transform);count++;
    }
    return count;
}
typedef struct {
    HCFrame title,channel,avatar,menu;
    CGFloat font,secondary;
    NSInteger lines,channelLines;
} RVHomeMetrics;
static char RVHomeCaptionKey;
@interface RVHomeCaption : UIView
@property(nonatomic,strong) UILabel *title,*channel;
@property(nonatomic,strong) UIView *logo;
@property(nonatomic,strong) UIView *dots;
@property(nonatomic,strong) CALayer *crop;
@property(nonatomic) BOOL rtl;
@property(nonatomic) RVHomeMetrics start,end;
@property(nonatomic) BOOL measured;
@property(nonatomic,strong) UIFont *nativeTitle,*nativeChannel;
@property(nonatomic) BOOL startsNative,endsNative;
@property(nonatomic) BOOL hasTypography,nativeTypography;
@end
@implementation RVHomeCaption @end

static void RVHomeReleaseCaption(UICollectionViewCell *cell) {
    [CATransaction begin];[CATransaction setDisableActions:YES];
    RVHomeResetTransform(cell.layer);
    for (RVHomeOverlay *overlay in objc_getAssociatedObject(cell,&RVHomeOverlaysKey))
        RVHomeResetTransform(overlay.layer);
    [CATransaction commit];
    objc_setAssociatedObject(cell,&RVHomeOverlaysKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    RVHomeCaption *v=objc_getAssociatedObject(cell,&RVHomeCaptionKey);
    if (!v) return;
    if (cell.layer.mask==v.crop) cell.layer.mask=nil;
    [v removeFromSuperview];
    objc_setAssociatedObject(cell,&RVHomeCaptionKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static RVHomeCaption *RVHomeMakeCaption(UICollectionView *list,UICollectionViewCell *cell,NSIndexPath *path,
                                        int destination,CGFloat targetWidth) {
    if (cell.layer.mask) return nil;
    RVHomeCardStyle *style=objc_getAssociatedObject(cell,&RVHomeCardKey);
    NSString *title=style.label.text,*channel=style.byline.text;
    UIColor *color=style.label.textColor,*secondary=style.byline.textColor;
    CALayer *avatar=style.avatar,*menu=style.menu;
    NSAttributedString *heading=RVObject(style.titleNode,"attributedText"),*line=RVObject(style.channelNode,"attributedText");
    CGRect tf=CGRectNull,cf=CGRectNull;
    if (style) {
        if (!style.title || !style.channel) return nil;
        tf=[cell.layer convertRect:style.title.bounds fromLayer:style.title];
        cf=[cell.layer convertRect:style.channel.bounds fromLayer:style.channel];
    }
    CGFloat width=cell.bounds.size.width,thumb=width*9/16;
    BOOL rtl=list.effectiveUserInterfaceLayoutDirection==UIUserInterfaceLayoutDirectionRightToLeft;
    if (!title.length) {
        // Single-column cards have no compact label. Read already mounted
        // text nodes once, never request new nodes during interpolation.
        id map=RVObject(RVObject(list,"dataController"),"visibleMap");
        if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@")) return nil;
        id root=RVCommentRow(map,path);
        if (RVHomeReclaim(root,cell)) RVHomeGet(list).reclaimedText++;
        CGFloat first=CGFLOAT_MAX,second=CGFLOAT_MAX;
        for (id node in RVCommentTextNodes(root)) {
            if (!RVBool(node,"isNodeLoaded")) continue;
            CALayer *p=RVObject(node,"layer");
            if (RVHomeReclaim(p,cell)) RVHomeGet(list).reclaimedText++;
            if (![p isKindOfClass:CALayer.class] || !RVHomeDescends(p,cell.layer) || p.hidden || p.opacity<.05) continue;
            CGRect f=[cell.layer convertRect:p.bounds fromLayer:p];
            CGFloat x=rtl ? width-CGRectGetMaxX(f) : f.origin.x;
            if (x<30 || x>72 || f.origin.y<thumb-2 || f.origin.y>thumb+95 || f.size.height<9) continue;
            NSAttributedString *text=RVObject(node,"attributedText");
            if (![text isKindOfClass:NSAttributedString.class] || !text.length) continue;
            if (f.origin.y<first) { line=heading;cf=tf;second=first;heading=text;tf=f;first=f.origin.y; }
            else if (f.origin.y>first+10 && f.origin.y<second) { line=text;cf=f;second=f.origin.y; }
        }
        if (!heading || !line || first>thumb+32) return nil;
        title=heading.string;channel=[line.string stringByReplacingOccurrencesOfString:@"\uFFFC" withString:@" \u00b7 "];
        color=[heading attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
        secondary=[line attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
        avatar=RVHomeControl(cell.layer,width,first,rtl,NO);
        menu=RVHomeControl(cell.layer,width,first,rtl,YES);
    }
    RVHomeCaption *v=[RVHomeCaption new];
    v.rtl=rtl;v.clipsToBounds=YES;v.userInteractionEnabled=NO;v.accessibilityElementsHidden=YES;
    v.title=[UILabel new];v.title.text=title;v.title.numberOfLines=3;
    v.title.textColor=[color isKindOfClass:UIColor.class] ? color : UIColor.labelColor;
    v.channel=[UILabel new];v.channel.text=channel;v.channel.numberOfLines=2;
    v.channel.textColor=[secondary isKindOfClass:UIColor.class] ? secondary : UIColor.secondaryLabelColor;
    v.title.textAlignment=v.channel.textAlignment=rtl ? NSTextAlignmentRight : NSTextAlignmentLeft;
    v.title.lineBreakMode=v.channel.lineBreakMode=NSLineBreakByTruncatingTail;
    [v addSubview:v.title];[v addSubview:v.channel];
    if (![heading isKindOfClass:NSAttributedString.class] || !heading.length ||
        ![line isKindOfClass:NSAttributedString.class] || !line.length || CGRectIsEmpty(cf)) return nil;
    id font=[heading attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL];
    id small=[line attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL];
    v.nativeTitle=[font isKindOfClass:UIFont.class] ? font : [UIFont systemFontOfSize:16 weight:UIFontWeightSemibold];
    v.nativeChannel=[small isKindOfClass:UIFont.class] ? small : [UIFont systemFontOfSize:12];
    v.startsNative=!style;v.endsNative=destination==1;
    // Coordinates here are local to the cell, not the caption's container.
    RVHomeMetrics a={0},b={0};
    a.title=RVHomeRect(style ? style.label.frame : tf);
    a.channel=RVHomeRect(style ? style.byline.frame : cf);
    a.font=style ? style.label.font.pointSize : v.nativeTitle.pointSize;
    a.secondary=style ? style.byline.font.pointSize : v.nativeChannel.pointSize;
    a.lines=style ? style.label.numberOfLines : MAX(1,lround(tf.size.height/v.nativeTitle.lineHeight));
    a.channelLines=style ? style.byline.numberOfLines : MAX(1,lround(cf.size.height/v.nativeChannel.lineHeight));
    if (avatar) {
        CGRect r=[cell.layer convertRect:avatar.bounds fromLayer:avatar];
        if (CGRectContainsRect(cell.bounds,r) && !CGRectIsEmpty(r)) {
            a.avatar=RVHomeRect(r);
            v.logo=[cell resizableSnapshotViewFromRect:r afterScreenUpdates:NO withCapInsets:UIEdgeInsetsZero];
            if (v.logo) { v.logo.clipsToBounds=YES;[v addSubview:v.logo]; }
        }
    }
    if (menu) {
        CGRect box=[cell.layer convertRect:menu.bounds fromLayer:menu];
        CGRect icon=CGRectMake(CGRectGetMidX(box)-10,CGRectGetMidY(box)-10,20,20);
        a.menu=RVHomeRect(icon);
        if (CGRectContainsRect(cell.bounds,icon))
            v.dots=[cell resizableSnapshotViewFromRect:icon afterScreenUpdates:NO withCapInsets:UIEdgeInsetsZero];
        if (!v.dots) {
            v.dots=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"ellipsis"]];
            v.dots.contentMode=UIViewContentModeScaleAspectFit;v.dots.tintColor=v.title.textColor;
        }
        [v addSubview:v.dots];
    }
    // Cache only numeric metrics for this entry and layout direction. On a
    // reverse pinch use the actual previous layout, even for custom fonts.
    RVHomeState *state=RVHomeGet(list);
    NSArray *sections=RVObject(state.owner,"sectionControllers");
    id entry=(NSUInteger)path.section<sections.count ? RVHomeEntry(sections[path.section],path.item) : nil;
    if (entry) {
        if (!state.captionMetrics) state.captionMetrics=[NSMapTable
            mapTableWithKeyOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality
            valueOptions:NSPointerFunctionsStrongMemory];
        NSMutableDictionary *cache=[state.captionMetrics objectForKey:entry];
        if (!cache || cache.count>8) {
            cache=[NSMutableDictionary dictionary];[state.captionMetrics setObject:cache forKey:entry];
        }
        cache[@[@(RVHomeColumns(list)),@(round(width*3)),@(rtl)]]=[NSData dataWithBytes:&a length:sizeof(a)];
        NSData *target=cache[@[@(destination),@(round(targetWidth*3)),@(rtl)]];
        if (target.length==sizeof(b)) { [target getBytes:&b length:sizeof(b)];v.measured=YES; }
    }
    CGFloat delta=(targetWidth-width)*.5625;
    if (!v.measured && destination>1) {
        // First visit to this width. Share the settled compact card rules.
        HCMeta m;
        CGFloat leading=rtl ? width-CGRectGetMaxX(cf) : cf.origin.x;
        if (!hcMetadata(targetWidth,tf.origin.y+delta,leading,cf.origin.y+delta,
                        cf.size.height,rtl,menu!=nil,&m)) return nil;
        b.title=m.title;b.channel=m.channel;b.avatar=m.avatar;
        b.menu=(HCFrame){m.menuX-10,m.menuY-10,20,20};
        b.font=m.font;b.secondary=targetWidth<160 ? 10.5 : 11.5;
        v.title.font=[UIFont systemFontOfSize:b.font weight:UIFontWeightSemibold];
        v.channel.font=[UIFont systemFontOfSize:b.secondary];
        b.lines=MAX(1,MIN(3,(NSInteger)floor((b.title.h+1)/v.title.font.lineHeight)));
        b.channelLines=cf.size.height>=24 ? 2 : 1;
        v.title.numberOfLines=b.lines;v.channel.numberOfLines=b.channelLines;
        b.title.h=MIN(b.title.h,ceil([v.title sizeThatFits:CGSizeMake(b.title.w,CGFLOAT_MAX)].height));
        b.channel.h=MIN(b.channel.h,ceil([v.channel sizeThatFits:CGSizeMake(b.channel.w,CGFLOAT_MAX)].height));
    } else if (!v.measured) {
        // Previously unseen single-column row. Recover the hidden native
        // geometry from the mounted nodes underneath the compact styling.
        b.title=RVHomeRect(tf);b.channel=RVHomeRect(cf);
        b.title.w+=targetWidth-width;b.channel.w+=targetWidth-width;
        b.title.y+=delta;b.channel.y+=delta;
        b.font=v.nativeTitle.pointSize;b.secondary=v.nativeChannel.pointSize;
        b.lines=MAX(1,lround(tf.size.height/v.nativeTitle.lineHeight));
        b.channelLines=MAX(1,lround(cf.size.height/v.nativeChannel.lineHeight));
        b.avatar=a.avatar;b.menu=a.menu;
        if (avatar) {
            CGPoint pos=[cell.layer convertPoint:avatar.position fromLayer:avatar.superlayer];
            CGFloat side=avatar.bounds.size.width;
            b.avatar=(HCFrame){pos.x-side/2+(rtl ? targetWidth-width : 0),pos.y-side/2+delta,side,side};
        }
        if (menu) {
            b.menu.x+=style ? -style.menuTransform.tx : 0;
            b.menu.x+=rtl ? 0 : targetWidth-width;
            b.menu.y+=delta-(style ? style.menuTransform.ty : 0);
        }
    }
    v.start=a;v.end=b;
    v.crop=[CALayer layer];v.crop.backgroundColor=UIColor.blackColor.CGColor;
    v.crop.frame=CGRectMake(0,0,width,thumb);
    objc_setAssociatedObject(cell,&RVHomeCaptionKey,v,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [list addSubview:v];v.layer.zPosition=2;
    cell.layer.mask=v.crop;return v;
}
static void RVHomeLayoutCaption(RVHomeCaption *v,HCFrame f,CGFloat p) {
    CGFloat thumb=f.w*.5625,h=f.h-thumb;
    if (h<=0) { v.hidden=YES;return; }
    v.hidden=NO;v.frame=CGRectMake(f.x,f.y+thumb,f.w,h);
    v.bounds=CGRectMake(0,thumb,f.w,h);
    RVHomeMetrics a=v.start,b=v.end;
    CGFloat font=a.font+(b.font-a.font)*p,small=a.secondary+(b.secondary-a.secondary)*p;
    BOOL native=p<.5 ? v.startsNative : v.endsNative;
    BOOL changed=!v.hasTypography || native!=v.nativeTypography;
    if (changed || v.title.font.pointSize!=font)
        v.title.font=native ? [v.nativeTitle fontWithSize:font] : [UIFont systemFontOfSize:font weight:UIFontWeightSemibold];
    if (changed || v.channel.font.pointSize!=small)
        v.channel.font=native ? [v.nativeChannel fontWithSize:small] : [UIFont systemFontOfSize:small];
    v.nativeTypography=native;v.hasTypography=YES;
    NSInteger lines=MAX(1,lround(a.lines+(b.lines-a.lines)*p));
    NSInteger channelLines=MAX(1,lround(a.channelLines+(b.channelLines-a.channelLines)*p));
    if (v.title.numberOfLines!=lines) v.title.numberOfLines=lines;
    if (v.channel.numberOfLines!=channelLines) v.channel.numberOfLines=channelLines;
    HCFrame title=hcTween(a.title,b.title,p),channel=hcTween(a.channel,b.channel,p);
    // Keep the first line top-aligned when a label wraps at a new width.
    if (p>0 && p<1) {
        title.h=MIN(channel.y-title.y,ceil([v.title sizeThatFits:CGSizeMake(title.w,CGFLOAT_MAX)].height));
        channel.h=MIN(h+thumb-channel.y,ceil([v.channel sizeThatFits:CGSizeMake(channel.w,CGFLOAT_MAX)].height));
    }
    v.title.frame=RVHomeCGRect(title);v.channel.frame=RVHomeCGRect(channel);
    v.logo.frame=RVHomeCGRect(hcTween(a.avatar,b.avatar,p));
    v.logo.layer.cornerRadius=v.logo.bounds.size.width*.5;
    v.dots.frame=RVHomeCGRect(hcTween(a.menu,b.menu,p));
}
