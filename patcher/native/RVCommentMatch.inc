// SPDX-License-Identifier: MIT
// Compare only the text of the tapped preview. Keep punctuation and case:
// two different comments with a common opening must not select a random row.
static NSString *RVCommentText(NSString *text) {
    if (![text isKindOfClass:NSString.class] || !text.length || text.length>16384) return nil;
    // A collapsed text run can contain invisible layout and bidi marks.
    static NSCharacterSet *marks;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        marks=[NSCharacterSet characterSetWithCharactersInString:@"\u200b\u200e\u200f\u2060\ufeff"];
    });
    if ([text rangeOfCharacterFromSet:marks].location!=NSNotFound)
        text=[[text componentsSeparatedByCharactersInSet:marks] componentsJoinedByString:@""];
    NSArray *parts=[text componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSMutableString *result=[NSMutableString string];
    for (NSString *word in parts) if (word.length) {
        if (result.length) [result appendString:@" "];
        [result appendString:word];
    }
    for (NSString *suffix in @[@"… Read more",@"... Read more",@"…Read more",@"...Read more"])
        if ([result hasSuffix:suffix]) { [result deleteCharactersInRange:NSMakeRange(result.length-suffix.length,suffix.length)];break; }
    if ([result hasSuffix:@"…"]) [result deleteCharactersInRange:NSMakeRange(result.length-1,1)];
    else if ([result hasSuffix:@"..."]) [result deleteCharactersInRange:NSMakeRange(result.length-3,3)];
    return [[result stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet] precomposedStringWithCanonicalMapping];
}
static BOOL RVCommentSameText(NSString *preview,NSString *body) {
    if (preview.length<8 || body.length<8) return NO;
    if ([preview isEqualToString:body]) return YES;
    return MIN(preview.length,body.length)>=24 && ([body hasPrefix:preview] || [preview hasPrefix:body]);
}
// All inputs are window coordinates. The collection may already start
// below the header. Never add the header height twice.
static double RVCommentTop(double viewportTop,double headerBottom,double insetEdge,BOOL hasHeader) {
    return MAX(viewportTop,hasHeader ? headerBottom : insetEdge);
}
static BOOL RVCommentAtTop(double rowTop,double top) {
    return rowTop>=top-1 && rowTop<=top+1;
}
// Clamp to the actual scrollable interval at either end.
static double RVCommentOffset(double offset,double anchor,double goal,double minimum,double maximum) {
    return MAX(minimum,MIN(maximum,offset+anchor-goal));
}
static BOOL RVCommentReadable(double y,double height,double top,double bottom) {
    return height>0 && y>=top-1 && y+MIN(height,48.0)<=bottom+1;
}
static NSIndexPath *RVCommentUniqueRow(NSString *preview,NSDictionary<NSIndexPath *,NSArray<NSString *> *> *rows,BOOL *ambiguous) {
    *ambiguous=NO;
    NSIndexPath *match=nil;
    for (NSIndexPath *path in rows) {
        for (NSString *body in rows[path]) if (RVCommentSameText(preview,body)) {
            if (match) { *ambiguous=YES;return nil; }
            match=path;break;
        }
    }
    return match;
}
