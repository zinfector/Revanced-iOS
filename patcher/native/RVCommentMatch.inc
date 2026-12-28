// SPDX-License-Identifier: MIT
// Compare only the text of the tapped preview. Keep punctuation and case:
// two different comments with a common opening must not select a random row.
static NSString *RVCommentText(NSString *text) {
    if (![text isKindOfClass:NSString.class] || !text.length || text.length>16384) return nil;
    NSArray *parts=[text componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSMutableString *result=[NSMutableString string];
    for (NSString *word in parts) if (word.length) {
        if (result.length) [result appendString:@" "];
        [result appendString:word];
    }
    if ([result hasSuffix:@"…"]) [result deleteCharactersInRange:NSMakeRange(result.length-1,1)];
    else if ([result hasSuffix:@"..."]) [result deleteCharactersInRange:NSMakeRange(result.length-3,3)];
    return [[result stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet] precomposedStringWithCanonicalMapping];
}
static BOOL RVCommentSameText(NSString *preview,NSString *body) {
    if (preview.length<8 || body.length<8) return NO;
    if ([preview isEqualToString:body]) return YES;
    return preview.length>=24 && [body hasPrefix:preview];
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
