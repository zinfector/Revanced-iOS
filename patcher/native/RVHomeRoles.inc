// SPDX-License-Identifier: MIT
// Classify the original top-level entry once while preparing Home's model.
// Reuse read-only renderer decoders, never UI bindings, requests or settings.
static HCRole RVHomeRoleForEntry(id entry) {
    if (!entry || !NSThread.isMainThread) return HCFull;
    if (RVAdIsReplacement(entry)) return HCPlaceholder;
    id element=RVAdRootElement(entry);
    if (!element) {
        id renderer=RVDAUILegacyRenderer(entry,NULL);
        if (!renderer || ![@[@"YTIVideoRenderer",@"YTIVideoWithContextRenderer",@"YTIVideoCardRenderer"]
                           containsObject:NSStringFromClass([renderer class])]) return HCFull;
        if (!RVAdResolve(renderer,"isAd",@"B@:") || RVBool(renderer,"isAd")) return HCFull;
        return RVVideoIDValid(RVAdResolvedObject(renderer,"videoId")) ? HCVideo : HCFull;
    }
    id options=RVAdResolvedObject(element,"compatibilityOptions");
    if (!RVAdResolve(options,"hasAdLoggingData",@"B@:") || RVBool(options,"hasAdLoggingData")) return HCFull;
    NSData *data=RVAdResolvedObject(element,"elementData");
    if (![data isKindOfClass:NSData.class] || !data.length || data.length>2*1024*1024) return HCFull;
    // A video inside a shelf, post or other wrapper is not a standalone tile.
    NSData *root=RVDACheckedPath(data,@[@1],NULL,NULL);
    if (!root || RVDAChild(root,484616221)) return HCFull;
    NSData *component=RVDACheckedPath(root,@[@168777401],NULL,NULL);
    NSString *key=RVDATemplate(component);
    if (!key) return HCFull;
    NSString *name=RVDAResourceParts(key)[@"basename"];
    if ([name isEqual:@"cell_divider.eml"] || [name isEqual:@"spacing_cell.eml"]) return HCSpacer;
    if (RVDALiveCardCandidate(key)) {
        // Accept direct and wrapped watch commands with a matching presentation.
        // A Reel preview can have a valid video ID and the same template.
        NSDictionary *card=RVDALiveCardContract(RVDACheckedPath(component,@[@5],NULL,NULL));
        return [card[@"blocker"] isEqual:@"ready"] &&
               [card[@"terminal_extension"] unsignedIntValue]==48687757 &&
               RVVideoIDValid(card[@"video"]) ? HCVideo : HCFull;
    }
    if (![@[@"video_card.eml-js",@"video_card_content.eml-js",@"video_with_context_slots.eml-js"]
          containsObject:name ?: @""]) return HCFull;
    // Bundled recipes pin exact template revisions and video data paths.
    RVDAProjection *profile=RVDAProfile(data,nil);
    if (!profile || ![profile.componentPath isEqual:@[@1,@168777401]] ||
        ![profile.route isEqual:key] || profile.watchTitle || profile.shelfCard ||
        !profile.imageRole || !RVVideoIDValid(profile.video)) return HCFull;
    return HCVideo;
}
