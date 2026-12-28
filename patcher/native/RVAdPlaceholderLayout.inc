// SPDX-License-Identifier: MIT
// The Elements collection measures nodes independently of viewSizeThatFits:.
// Preserve section/item identities for relative mutations and their undo.
typedef struct { CGSize min,max; } RVAdSizeRange;
static BOOL RVAdPlaceholderAt(id section,NSInteger index) {
    if (!section || index<0 || !RVCan(section,"numberOfItems",@"q@:")) return NO;
    NSInteger count=((NSInteger(*)(id,SEL))objc_msgSend)(section,sel_registerName("numberOfItems"));
    if (index>=count) return NO;
    id model=RVObject(section,"viewModel");
    if (!RVCan(model,"entryAtIndex:",@"@@:Q")) return NO;
    id entry=((id(*)(id,SEL,NSUInteger))objc_msgSend)(model,sel_registerName("entryAtIndex:"),(NSUInteger)index);
    return RVAdIsReplacement(entry);
}
static RVAdSizeRange RVAdPlaceholderRange(RVAdSizeRange native,id section,NSInteger index) {
    if (!RVEnabled(@"feed_ads") || !RVAdPlaceholderAt(section,index)) return native;
    // A zero-sized item can invalidate the collection's flow layout. Reserve
    // one point for a private empty entry while leaving both widths intact.
    if (!(native.max.height>=1)) return native;
    native.min.height=1;native.max.height=1;
    RVDisplayEvent(nil,@"marked_placeholder_height_constrained",1);
    return native;
}
static void RVInstallAdPlaceholderLayout(void) {
    RVAdHook(@"YTCollectionViewController",@"collectionNode:constrainedSizeForItemAtIndexPath:",
             @"{?={CGSize=dd}{CGSize=dd}}@:@@",NO,^id(IMP original,SEL sel) {
        return ^RVAdSizeRange(id owner,id node,NSIndexPath *path) {
            RVAdSizeRange native=((RVAdSizeRange(*)(id,SEL,id,id))original)(owner,sel,node,path);
            if (!RVEnabled(@"feed_ads") || ![path isKindOfClass:NSIndexPath.class] || path.length!=2 ||
                ![owner isKindOfClass:NSClassFromString(@"YTAppCollectionViewController")]) return native;
            NSArray *sections=RVObject(owner,"sectionControllers");
            NSUInteger section=[path indexAtPosition:0],item=[path indexAtPosition:1];
            if (![sections isKindOfClass:NSArray.class] || section>=sections.count || item>NSIntegerMax) return native;
            return RVAdPlaceholderRange(native,sections[section],(NSInteger)item);
        };
    });
}
