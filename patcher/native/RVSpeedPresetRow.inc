// SPDX-License-Identifier: MIT
// Geometry is in the sheet's coordinate space, never device pixels.
typedef struct { int rate; CGRect rect; } RVSpeedLabel;
static int RVSpeedPresetRate(NSString *text) {
    if (!text.length || text.length>16) return 0;
    // A leading inline badge is represented by an attachment character.
    if ([text characterAtIndex:0]==0xfffc) text=[text substringFromIndex:1];
    NSString *value=[text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (value.length<1 || value.length>5 || [value characterAtIndex:0]<'1' || [value characterAtIndex:0]>'3') return 0;
    value=[value stringByReplacingOccurrencesOfString:@"," withString:@"."];
    if ([value hasSuffix:@"x"] || [value hasSuffix:@"×"]) value=[value substringToIndex:value.length-1];
    if ([value isEqual:@"1.25"]) return 125;
    if ([value isEqual:@"1.5"] || [value isEqual:@"1.50"]) return 150;
    if ([value isEqual:@"2.0"] || [value isEqual:@"2.00"] || [value isEqual:@"2"]) return 200;
    if ([value isEqual:@"3.0"] || [value isEqual:@"3.00"] || [value isEqual:@"3"]) return 300;
    return 0;
}
// Require the neighboring presets on one baseline. The last label can be
// offset by a leading icon. Accept either reading direction.
static CGRect RVSpeedPresetFrame(RVSpeedLabel *labels,NSUInteger count,NSUInteger target) {
    if (target>=count || labels[target].rate!=300) return CGRectZero;
    CGRect last=labels[target].rect;
    CGFloat y=CGRectGetMidY(last),x=CGRectGetMidX(last);
    CGFloat centers[3]={0};
    unsigned mask=0;
    for (NSUInteger i=0;i<count;i++) {
        CGRect r=labels[i].rect;
        if (CGRectIsEmpty(r) || fabs(CGRectGetMidY(r)-y)>6) continue;
        int rate=labels[i].rate;
        int slot=rate==125 ? 0 : rate==150 ? 1 : rate==200 ? 2 : -1;
        if (slot<0) continue;
        if (mask & (1u<<slot)) return CGRectZero;
        mask|=1u<<slot;
        centers[slot]=CGRectGetMidX(r);
    }
    if (mask!=7 || CGRectIsEmpty(last)) return CGRectZero;
    CGFloat pitch=centers[2]-centers[1],width=fabs(pitch);
    if (!(width>=42 && width<=180 && fabs(centers[1]-centers[0]-pitch)<width*.2 &&
          fabs(x-centers[2]-pitch)<width*.35)) return CGRectZero;
    CGFloat buttonWidth=width-7;
    return CGRectMake(centers[2]+pitch-buttonWidth/2,y-16,buttonWidth,32);
}
static BOOL RVSpeedThreeXConfirmed(float observed) {
    return isfinite(observed) && fabsf(observed-3.f)<.005f;
}
