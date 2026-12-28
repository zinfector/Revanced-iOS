#include "../native/RVIntervals.h"
#include "../native/RVSponsorSwipe.h"
#include "../native/RVImageHeader.h"
#include "../native/RVMiniplayerSupport.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"interval check failed on line %d\n",__LINE__);return 1; } } while (0)
int main(void) {
    CHECK(RVSPRightward(150,10) && !RVSPRightward(-150,0) && !RVSPRightward(30,50));
    CHECK(RVSPCommitSwipe(42,3,80,120));
    CHECK(RVSPCommitSwipe(17,-2,580,120));
    CHECK(!RVSPCommitSwipe(9,0,580,120));
    CHECK(!RVSPCommitSwipe(28,2,20,120));
    CHECK(!RVSPCommitSwipe(-61,2,80,120));
    CHECK(!RVSPCommitSwipe(80,83,920,120));
    CHECK(!RVSPCommitSwipe(50,0,-500,120));
    CHECK(!RVSPCommitSwipe(50,0,30,NAN));
    CHECK(!RVSPCommitSwipe(50,NAN,30,120));
    RVInterval ranges[]={{0,4},{2,8},{8,10},{12,14},{12,13},{20,30}},out[6];
    CHECK(RVMergeIntervals(ranges,6,out,6)==3);
    CHECK(out[0].start==0 && out[0].end==10 && out[1].start==12 && out[1].end==14 && out[2].end==30);
    CHECK(RVMergeIntervals(ranges,6,out,2)==0);
    RVInterval unordered[]={{5,7},{0,4}};CHECK(RVMergeIntervals(unordered,2,out,6)==0);
    RVInterval invalid[]={{0,NAN}};CHECK(RVMergeIntervals(invalid,1,out,6)==0);
    CHECK(!RVIntervalValid((RVInterval){-1,2},0,0));CHECK(!RVIntervalValid((RVInterval){2,2},0,0));
    CHECK(RVIntervalValid((RVInterval){2,2},1,0));CHECK(!RVIntervalValid((RVInterval){0,INFINITY},0,0));
    CHECK(!RVIntervalValid((RVInterval){0,.1},0,.2));CHECK(RVIntervalValid((RVInterval){0,.2},0,.2));
    double left,size;
    RVInterval full=RVSeekWindow(100,NAN,NAN),clip=RVSeekWindow(100,20,80);
    CHECK(full.start==0 && full.end==100 && clip.start==20 && clip.end==80);
    CHECK(RVSeekWindow(100,0,0).end==100 && RVSeekWindow(100,90,10).start==0);
    CHECK(RVMarkerBounds((RVInterval){25,50},full,200,&left,&size) && left==50 && size==50);
    CHECK(RVMarkerBounds((RVInterval){90,200},full,200,&left,&size) && left==180 && size==20);
    CHECK(RVMarkerBounds((RVInterval){50,50},full,200,&left,&size) && left==99 && size==2);
    CHECK(RVMarkerBounds((RVInterval){0,0},full,200,&left,&size) && left==0 && size==2);
    CHECK(RVMarkerBounds((RVInterval){100,100},full,200,&left,&size) && left==198 && size==2);
    CHECK(RVMarkerBounds((RVInterval){50,50.5},full,200,&left,&size) && left==100 && size==1);
    CHECK(RVMarkerBounds((RVInterval){0,35},clip,796,&left,&size) && left==0 && size==199);
    CHECK(RVMarkerBounds((RVInterval){65,100},clip,440,&left,&size) && left==330 && size==110);
    CHECK(!RVMarkerBounds((RVInterval){3,15},clip,440,&left,&size));
    CHECK(!RVMarkerBounds((RVInterval){80,90},clip,440,&left,&size));
    CHECK(!RVMarkerBounds((RVInterval){101,110},full,200,&left,&size));
    CHECK(!RVMarkerBounds((RVInterval){0,10},RVSeekWindow(0,NAN,NAN),200,&left,&size));
    CHECK(!RVMarkerBounds((RVInterval){0,10},full,NAN,&left,&size));
    const uint8_t jpeg[]={0xff,0xd8,0xff},png[]={0x89,'P','N','G','\r','\n',0x1a,'\n'},webp[]="RIFF0000WEBP";
    CHECK(RVImagePrefixValid(jpeg,3));CHECK(!RVImagePrefixValid(jpeg,2));
    CHECK(RVImagePrefixValid(png,8));CHECK(!RVImagePrefixValid(png,7));
    CHECK(RVImagePrefixValid(webp,12));CHECK(!RVImagePrefixValid(webp,11));CHECK(!RVImagePrefixValid((const uint8_t *)"not an image",12));
    CHECK(RVImageResponseValid(206,"image/jpeg",32));CHECK(RVImageResponseValid(200,"image/webp",-1));
    CHECK(!RVImageResponseValid(404,"image/jpeg",32));CHECK(!RVImageResponseValid(204,"image/jpeg",0));
    CHECK(!RVImageResponseValid(200,"text/html",100));CHECK(!RVImageResponseValid(200,"image/jpeg",6*1024*1024));
    CHECK(RVMiniplayerDimension(192,0,430,932)==192);
    CHECK(RVMiniplayerDimension(192,300,430,932)==300);
    CHECK(RVMiniplayerDimension(192,480,430,932)==398);
    CHECK(RVMiniplayerDimension(192,300,932,430)==300);
    CHECK(RVMiniplayerDimension(192,300,180,300)==192);
    CHECK(RVMiniplayerDimension(192,169,430,932)==192);
    CHECK(RVMiniplayerDimension(192,481,430,932)==192);
    CHECK(RVMiniplayerDimension(192,NAN,430,932)==192);
    CHECK(RVMiniplayerDimension(192,300,NAN,932)==192);
    CHECK(isnan(RVMiniplayerDimension(NAN,300,430,932)));
    CHECK(RVMiniplayerDimension(0,300,430,932)==0);
    CHECK(RVMiniplayerAlpha(.8,.5)==.4);
    CHECK(RVMiniplayerAlpha(.8,0)==0 && RVMiniplayerAlpha(.8,1)==.8);
    CHECK(RVMiniplayerAlpha(.8,-1)==.8 && RVMiniplayerAlpha(.8,2)==.8);
    CHECK(RVMiniplayerAlpha(.8,NAN)==.8 && isnan(RVMiniplayerAlpha(NAN,.5)));
    puts("Shared native interval and marker geometry checks passed.");return 0;
}
