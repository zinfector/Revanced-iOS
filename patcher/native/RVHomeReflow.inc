// SPDX-License-Identifier: MIT
// Keep the real thumbnail/player at 16:9 during a pinch. Only that portion
// of the cell is transformed. Text lives on the unscaled collection plane.
static char RVHomeCaptionKey;
@interface RVHomeCaption : UIView
@property(nonatomic,strong) UILabel *title,*channel;
@property(nonatomic,strong) UIView *logo;
@property(nonatomic,strong) UIImageView *dots;
@property(nonatomic,strong) CALayer *crop;
@property(nonatomic) BOOL rtl;
@property(nonatomic) CGFloat currentFont;
@end
@implementation RVHomeCaption @end

static void RVHomeReleaseCaption(UICollectionViewCell *cell) {
    RVHomeCaption *v=objc_getAssociatedObject(cell,&RVHomeCaptionKey);
    if (!v) return;
    if (cell.layer.mask==v.crop) cell.layer.mask=nil;
    [v removeFromSuperview];
    objc_setAssociatedObject(cell,&RVHomeCaptionKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static RVHomeCaption *RVHomeMakeCaption(UICollectionView *list,UICollectionViewCell *cell,NSIndexPath *path) {
    if (cell.layer.mask) return nil;
    RVHomeCardStyle *style=objc_getAssociatedObject(cell,&RVHomeCardKey);
    NSString *title=style.label.text,*channel=style.byline.text;
    UIColor *color=style.label.textColor,*secondary=style.byline.textColor;
    CALayer *avatar=style.avatar;
    CGFloat width=cell.bounds.size.width,thumb=width*9/16;
    BOOL rtl=list.effectiveUserInterfaceLayoutDirection==UIUserInterfaceLayoutDirectionRightToLeft;
    if (!title.length) {
        // Single-column cards have no compact label. Read already mounted
        // text nodes once, never request new nodes during interpolation.
        id map=RVObject(RVObject(list,"dataController"),"visibleMap");
        if (!RVCan(map,"elementForItemAtIndexPath:",@"@@:@")) return nil;
        id root=RVCommentRow(map,path);
        CGFloat first=CGFLOAT_MAX,second=CGFLOAT_MAX;
        NSAttributedString *heading=nil,*line=nil;
        for (id node in RVCommentTextNodes(root)) {
            if (!RVBool(node,"isNodeLoaded")) continue;
            CALayer *p=RVObject(node,"layer");
            if (![p isKindOfClass:CALayer.class] || !RVHomeDescends(p,cell.layer) || p.hidden || p.opacity<.05) continue;
            CGRect f=[cell.layer convertRect:p.bounds fromLayer:p];
            CGFloat x=rtl ? width-CGRectGetMaxX(f) : f.origin.x;
            if (x<30 || x>72 || f.origin.y<thumb-2 || f.origin.y>thumb+95 || f.size.height<9) continue;
            NSAttributedString *text=RVObject(node,"attributedText");
            if (![text isKindOfClass:NSAttributedString.class] || !text.length) continue;
            if (f.origin.y<first) { line=heading;second=first;heading=text;first=f.origin.y; }
            else if (f.origin.y>first+10 && f.origin.y<second) { line=text;second=f.origin.y; }
        }
        if (!heading || first>thumb+32) return nil;
        title=heading.string;channel=[line.string stringByReplacingOccurrencesOfString:@"\uFFFC" withString:@" \u00b7 "];
        color=[heading attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
        secondary=[line attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL];
        avatar=RVHomeControl(cell.layer,width,first,rtl,NO);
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
    v.dots=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"ellipsis"]];
    v.dots.contentMode=UIViewContentModeScaleAspectFit;v.dots.tintColor=v.title.textColor;[v addSubview:v.dots];
    if (avatar) {
        CGRect r=[cell.layer convertRect:avatar.bounds fromLayer:avatar];
        if (CGRectContainsRect(cell.bounds,r) && !CGRectIsEmpty(r)) {
            // Only the small square channel image is copied. No text.
            v.logo=[cell resizableSnapshotViewFromRect:r afterScreenUpdates:NO withCapInsets:UIEdgeInsetsZero];
            if (v.logo) { v.logo.clipsToBounds=YES;[v addSubview:v.logo]; }
        }
    }
    v.crop=[CALayer layer];v.crop.backgroundColor=UIColor.blackColor.CGColor;
    v.crop.frame=CGRectMake(0,0,width,thumb);
    objc_setAssociatedObject(cell,&RVHomeCaptionKey,v,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    cell.layer.mask=v.crop;[list addSubview:v];return v;
}
static void RVHomeLayoutCaption(RVHomeCaption *v,HCFrame f) {
    CGFloat w=f.w,h=f.h-w*9/16;
    if (h<=0) { v.hidden=YES;return; }
    v.hidden=NO;v.frame=CGRectMake(f.x,f.y+w*9/16,w,h);
    // Remeasure at point sizes and live widths. Never scale a text layer.
    CGFloat font=round(MIN(16,MAX(12,12+(w-136)/40))*2)/2;
    if (v.currentFont!=font) {
        v.currentFont=font;
        v.title.font=[UIFont systemFontOfSize:font weight:UIFontWeightSemibold];
        v.channel.font=[UIFont systemFontOfSize:MIN(12,font-1) weight:UIFontWeightRegular];
    }
    CGFloat top=9,line=v.channel.font.lineHeight,logo=w<160 ? 16 : 18;
    CGFloat lines=MIN(3,MAX(1,floor((h-top-5-line*2)/v.title.font.lineHeight)));
    v.title.numberOfLines=(NSInteger)lines;
    CGFloat titleHeight=ceil([v.title sizeThatFits:CGSizeMake(w-12,CGFLOAT_MAX)].height);
    v.title.frame=CGRectMake(6,top,w-12,titleHeight);
    CGFloat y=top+titleHeight+5;
    v.logo.frame=CGRectMake(v.rtl ? w-6-logo : 6,y+(line-logo)/2,logo,logo);
    v.logo.layer.cornerRadius=logo*.5;
    CGFloat leading=v.logo ? 10+logo : 6;
    CGFloat available=w-leading-30;
    CGFloat metadataHeight=ceil([v.channel sizeThatFits:CGSizeMake(available,CGFLOAT_MAX)].height);
    v.channel.frame=CGRectMake(v.rtl ? 30 : leading,y,available,metadataHeight);
    v.dots.frame=CGRectMake(v.rtl ? 7 : w-23,y+(line-16)/2,16,16);
}
