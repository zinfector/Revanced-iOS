// SPDX-License-Identifier: MIT
#include "../native/RVHomeGeometry.h"
#include <float.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Home geometry failed at line %d\n",__LINE__); return 1; } } while (0)
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))

static int separated(HCFrame a,HCFrame b) {
    return a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y;
}
int main(void) {
    CHECK(hcMaxColumns(383.99,180)==1 && hcMaxColumns(384,180)==2);
    CHECK(hcMaxColumns(440,180)==2 && hcMaxColumns(572,180)==3);
    CHECK(hcMaxColumns(NAN,180)==1 && hcMaxColumns(440,0)==1);
    CHECK(hcPhoneColumns(440)==3 && hcPhoneColumns(390)==3 && hcPhoneColumns(367)==2);
    CHECK(hcMenuCandidate(136-(108-8),100,90,48,48));
    CHECK(hcMenuCandidate(208-(180-8),140,130,24,24));
    CHECK(!hcMenuCandidate(80,100,90,36,36));
    CHECK(!hcMenuCandidate(36,148,90,48,48));
    CHECK(!hcMenuCandidate(36,100,90,64,95));
    CHECK(hcWidth(440,3)==136 && hcPhoneColumns(368)==3 && hcPhoneColumns(230)==1);
    HCMeta row;
    CHECK(hcMetadata(208,130,56,175,16,0,1,&row));
    CHECK(row.title.x==6 && row.title.w==196 && row.avatar.x==row.title.x);
    CHECK(row.avatar.y+row.avatar.h/2==182 && row.channel.x==28 && row.channel.w==150);
    CHECK(row.menuY==182 && row.menuX==193);
    CHECK(hcMetadata(136,89,56,133,16,1,0,&row));
    CHECK(row.title.x==38 && row.title.w==92 && row.avatar.x==114 && row.channel.w==104);
    CHECK(hcMetadata(136,89,56,133,16,0,1,&row) && row.avatar.x==6 && row.channel.x==26);
    CHECK(row.channel.w==80 && row.title.w==124 && row.menuX==121 && row.menuY==140);
    CHECK(hcMetadata(136,89,56,133,16,1,1,&row) && row.menuX==15 && row.channel.x==30);
    CHECK(hcPinchFraction(.7,3,3)==0 && hcPinchFraction(1.2,1,3)==0);
    CHECK(fabs(hcPinchFraction(.91,2,3)-.5)<.00001 && hcPinchFraction(1.5,2,3)==1);
    CHECK(hcPinchFraction(.82,1,3)==1 && hcPinchFraction(1.22,3,3)==1);
    CHECK(!hcPinchStarts(0,100) && !hcPinchStarts(100,NAN) && !hcPinchStarts(100,0));
    CHECK(!hcPinchStarts(120,120) && !hcPinchStarts(120,122.9) && !hcPinchStarts(120,117.1));
    CHECK(hcPinchStarts(120,117) && hcPinchStarts(120,123));
    CHECK(hcTravel(100,99,1,3)<0 && hcTravel(100,82,1,3)>-.4);
    CHECK(hcTravel(100,101,1,3)==0 && hcTravel(100,99,3,3)==0);
    CHECK(hcTravel(100,71,1,3)==-.5 && hcTravel(100,129,2,3)==.5);
    CHECK(hcTravel(0,50,1,3)==0 && hcTravel(100,NAN,2,3)==0);
    CHECK(hcFeedback(100,90,3,3)==0 && hcFeedback(100,110,1,3)==0);
    CHECK(hcFeedback(0,0,2,3)==0 && hcFeedback(100,NAN,2,3)==0);
    CHECK(hcFeedback(100,42,2,3)==-.625 && hcFeedback(100,158,2,3)==.625);
    CHECK(fabs(hcFeedback(100,216,2,3)-.775)<1e-6);
    CHECK(hcFollow(.25,.24,1./120)==.24);
    CHECK(hcSettleTime(0,.35)==.025 && hcSettleTime(.05,-.01)==.05);
    for (int hz=60;hz<=120;hz+=60) for (int sign=-1;sign<=1;sign+=2) {
        double progress=0;
        for (int tick=1;tick<=hz;tick++) {
            double offset=fmin(1,fmin(tick*3./hz,(hz-tick)*3./hz))*90;
            double goal=hcFeedback(170,170+sign*offset,2,3);
            double next=hcFollow(progress,goal,1./hz);
            if (tick<=hz/3) CHECK(sign*next>sign*progress);
            else if (tick<=hz*2/3) CHECK(next==progress && fabs(next)<.75);
            else CHECK(sign*next<sign*progress);
            progress=next;
        }
        CHECK(progress==0);
    }
    for (int sign=-1;sign<=1;sign+=2) for (int start=80;start<=360;start+=10) {
        double previous=0;
        for (int d=1;d<=((sign<0) ? start-1 : 300);d++) {
            double span=start+sign*d;
            double progress=sign*hcFeedback(start,span,2,3);
            CHECK(progress>previous && progress<1 && progress-previous<.018);
            if (d==60) CHECK(progress>.4 && progress<.65);
            previous=progress;
        }
        double step=hcTravelDistance(start,sign<0);
        double halfway=start+sign*step*.51;
        CHECK(fabs(hcFeedback(start,halfway,2,3))<.5);
        CHECK(hcRelease(2,3,hcTravel(start,halfway,2,3),0,1)==2-sign);
    }
    CHECK(hcRelease(2,3,-.50,0,1)==3 && hcRelease(2,3,.50,0,1)==1);
    CHECK(hcRelease(2,3,.49,0,0)==2 && hcRelease(2,3,-.49,0,0)==2);
    CHECK(hcRelease(2,3,-.18,-5,.02)==3 && hcRelease(2,3,.18,5,.02)==1);
    CHECK(hcRelease(2,3,.18,5,.12)==2 && hcRelease(2,3,-.18,5,.02)==2);
    CHECK(hcRelease(2,3,.06,20,.01)==2 && hcRelease(2,3,-.21,-1,.01)==2);
    CHECK(hcRelease(1,3,.9,10,.01)==1 && hcRelease(3,3,-.9,-10,.01)==3);
    CHECK(hcRelease(2,2,-.9,-10,.01)==2 && hcRelease(2,3,NAN,10,.01)==2);
    for (int finish=0;finish<=1;finish++) for (int i=1;i<100;i++) {
        double start=i*.01;
        for (int velocity=-12;velocity<=12;velocity++) {
            double last=start;
            for (int ms=0;ms<=200;ms+=5) {
                double p=hcSettle(start,finish,velocity,.18,ms*.001);
                CHECK(p>=0 && p<=1 && (finish ? p>=last : p<=last));
                last=p;
            }
            CHECK(last==finish);
        }
    }
    for (int sign=-1;sign<=1;sign+=2) for (int hz=60;hz<=120;hz+=60) {
        double progress=0;
        int active=0;
        for (int i=0;i<hz/4;i++) {
            double next=hcFollow(progress,sign,1./hz);
            if (fabs(next)<1) active++;
            CHECK(fabs(next-progress)<=.161 && fabs(next)>=fabs(progress));
            CHECK(fabs(hcPinchFraction(hcPreviewScale(next),2,3)-fabs(next))<1e-6);
            progress=next;
        }
        CHECK(active>=6 && progress==sign && fabs(hcFollow(progress,0,1./hz))<1);
    }
    CHECK(hcOverlayKind(136,(HCFrame){0,0,136,76.5})==HCFree);
    CHECK(hcOverlayKind(208,(HCFrame){60,44,30,20})==HCFree);
    const double widths[]={440,208,136,208,440};
    for (int j=0;j<4;j++) for (int i=0;i<=100;i++) {
        double w=widths[j],dest=w+(widths[j+1]-w)*i/100.,s=dest/w;
        HCFrame badges[]={{w-52,w*.5625-26,44,18},{8,8,24,24},{0,w*.5625-3,w,3}};
        for (int k=0;k<3;k++) {
            HCFrame a=badges[k];
            HCOverlay kind=hcOverlayKind(w,a);
            CHECK(kind==(k==2 ? HCProgress : HCCorner));
            double ax=.25,ay=.75;
            HCFrame t=hcOverlayTransform(w,dest,a,kind,ax,ay);
            double x=(a.x+(1-t.w)*a.w*ax+t.x)*s,y=(a.y+(1-t.h)*a.h*ay+t.y)*s;
            CHECK(fabs(t.w*a.w*s-(k==2 ? dest : a.w))<1e-6 && fabs(t.h*a.h*s-a.h)<1e-6);
            CHECK(fabs(x-(k==2 ? 0 : k==1 ? 8 : dest-52))<1e-6);
            CHECK(fabs(y-(k==2 ? dest*.5625-3 : k==1 ? 8 : dest*.5625-26))<1e-6);
        }
    }
    HCFrame mid=hcTween((HCFrame){8,0,208,220},(HCFrame){296,20,136,180},.5);
    CHECK(mid.x==152 && mid.y==10 && mid.w==172 && mid.h==200);
    for (int i=0;i<=100;i++) {
        HCFrame start={8,230,208,229},end={296,12,136,188};
        HCFrame f=hcTween(start,end,i/100.);
        double dx,dy;
        double scale=hcMediaTransform(start,f,&dx,&dy);
        CHECK(fabs(start.x+start.w*(1-scale)/2+dx-f.x)<.00001);
        CHECK(fabs(start.y+start.h*(1-scale)/2+dy-f.y)<.00001);
        CHECK(fabs(start.w*.5625*scale-f.w*.5625)<.00001);
        CHECK(f.h-f.w*.5625>100);
    }
    CHECK(!hcMetadata(136,89,56,90,16,0,1,&row));
    CHECK(!hcMetadata(136,NAN,56,133,16,0,1,&row));
    CHECK(hcWidth(440,1)==440 && hcWidth(440,2)==208 && hcWidth(572,3)==180);
    HCInlineFit fit;
    HCFrame src={0,0,440,247.333333333333};
    HCFrame small={0,0,136,76.6666667},medium={0,0,208,117};
    CHECK(hcInlineControlScale(1,208,117)==1);
    CHECK(hcInlineControlScale(3,src.w,src.h)==1);
    CHECK(hcInlineControlScale(2,NAN,117)==1 && hcInlineControlScale(3,136,0)==1);
    HCFrame players[]={medium,small,medium,src,small,{0,0,112,63}};
    for (size_t i=0;i<COUNT(players);i++) {
        HCFrame p=players[i];
        double s=hcInlineControlScale(p.w==208 ? 2 : 3,p.w,p.h);
        CHECK(s>0 && s<=1 && 112*s<=p.h*.75 && 100*s<=p.w*.35);
        double logicalWidth=p.w/s,logicalHeight=p.h/s;
        CHECK(fabs(logicalWidth*s-p.w)<1e-6 && fabs(logicalHeight*s-p.h)<1e-6);
        CHECK(logicalWidth>=287.99 && logicalHeight>=161.99);
    }
    CHECK(hcBoxNeedsFit(src,medium) && hcBoxNeedsFit(small,medium));
    CHECK(hcBoxNeedsFit(medium,small) && hcBoxNeedsFit(src,small));
    CHECK(hcBoxNeedsFit(medium,src) && hcBoxNeedsFit(small,src));
    CHECK(!hcBoxNeedsFit(small,(HCFrame){0,0,136,76.5}) && !hcBoxNeedsFit(src,src));
    CHECK(!hcInlineFit(src,(HCFrame){0,0,NAN,100},0,0,&fit));
    for (int step=0;step<=200;step++) {
        double card=136+fabs(step-100.0)*.72;
        HCFrame dst={0,0,card,card*.5625};
        CHECK(hcInlineFit(src,dst,220,src.h*.5,&fit));
        CHECK(fabs(fit.scale*src.w-card)<.01 && fabs(fit.scale*src.h-dst.h)<.1);
        CHECK(fabs(220-220*fit.scale+fit.dx)<.01 && fabs(src.h*.5*(1-fit.scale)+fit.dy)<.1);
        CHECK(hcInlineFit(dst,dst,220,100,&fit) && fit.scale==1 && fit.dx==0 && fit.dy==0);
        CHECK(hcInlineFit((HCFrame){4,5,136,76.5},dst,68,38.25,&fit));
        CHECK(fabs(68+(4-68)*fit.scale+fit.dx)<.26);
        CHECK(fabs(38.25+(5-38.25)*fit.scale+fit.dy)<.26);
    }
    CHECK(hcProjectedHeight(440,343.6666667,208,2)==229);
    CHECK(hcProjectedHeight(440,323.6666667,208,2)==229);
    CHECK(hcProjectedHeight(440,367.6666667,208,2)==273);
    CHECK(hcProjectedHeight(440,387.6666667,208,2)==273);
    CHECK(fabs(hcProjectedHeight(208,229,136,3)-188.3333333)<.001);
    CHECK(fabs(hcProjectedHeight(208,273,136,3)-232.3333333)<.001);
    CHECK(fabs(hcProjectedHeight(136,188.3333333,208,2)-229)<.001);
    CHECK(hcWidth(440,4)==0 && hcWidth(24,2)==0 && hcWidth(INFINITY,2)==0);
    CHECK(hcSnap(1,2,.82,1)==2 && hcSnap(1,2,.83,1)==1);
    CHECK(hcSnap(2,2,1.22,1)==1 && hcSnap(2,2,1.21,1)==2);
    CHECK(hcSnap(1,3,.2,1)==2 && hcSnap(3,3,4,1)==2);
    CHECK(hcSnap(1,2,.7,0)==1 && hcSnap(2,2,.7,1)==2);
    CHECK(hcSnap(1,2,0,1)==1 && hcSnap(2,3,NAN,1)==2);

    HCItem mixed[]={{HCFull,60},{HCSpacer,8},{HCVideo,180},{HCSpacer,8},
                    {HCPlaceholder,333},{HCVideo,195},{HCSpacer,8},
                    {HCVideo,200},{HCFull,70},{HCVideo,120}};
    HCFrame out[COUNT(mixed)];
    double height=0;
    CHECK(hcPlan(mixed,COUNT(mixed),440,2,out,&height));
    CHECK(out[0].w==440 && out[1].w==440);
    CHECK(out[2].x==8 && out[2].y==68 && out[2].w==208);
    CHECK(out[5].x==224 && out[5].y==68 && out[5].w==208);
    CHECK(out[3].x==8 && out[3].y==248 && out[3].w==208);
    CHECK(out[6].x==224 && out[6].y==263);
    CHECK(out[4].x==0 && out[4].h==1 && out[4].w==440 && out[4].y==271);
    CHECK(out[7].x==8 && out[7].y==272);
    CHECK(out[8].x==0 && out[8].w==440 && out[8].y==480);
    CHECK(out[9].x==8 && out[9].y==550 && height==670);

    // Every six-item sequence of cards, full-width rows, strips and placeholders.
    HCItem sequence[6];
    for (unsigned mask=0;mask<4096;mask++) {
        for (unsigned i=0;i<6;i++) {
            HCRole role=(HCRole)((mask>>(2*i))&3u);
            sequence[i]=(HCItem){role,role==HCSpacer ? 8 : 130+i*17.25};
        }
        for (int columns=2;columns<=3;columns++) {
            double width=columns==2 ? 439.5 : 768;
            CHECK(hcPlan(sequence,6,width,columns,out,&height));
            double bottom=0;
            for (size_t i=0;i<6;i++) {
                HCFrame a=out[i];
                CHECK(a.x>=0 && a.y>=0 && a.w>0 && a.x+a.w<=width && a.y+a.h<=height);
                CHECK(a.h==(sequence[i].role==HCPlaceholder ? 1 : sequence[i].height));
                if (sequence[i].role==HCFull || sequence[i].role==HCPlaceholder) CHECK(a.w==width);
                if (sequence[i].role==HCVideo) CHECK(a.w==hcWidth(width,columns));
                for (size_t j=0;j<i;j++) CHECK(separated(a,out[j]));
                if (a.y+a.h>bottom) bottom=a.y+a.h;
            }
            CHECK(bottom==height);
        }
    }

    HCFrame before={0,400,440,300},after={8,200,208,180};
    double next=hcOffset(before,after,450,100,-12,700);
    CHECK(next==190 && hcOffset(after,before,next,100,-12,900)==450);
    CHECK(hcOffset(before,after,450,100,-12,100)==100);
    CHECK(hcOffset(before,after,450,100,-12,-30)==-12);
    CHECK(hcOffset(before,after,0,320,-12,300)==-12);
    before.h=0;
    CHECK(hcOffset(before,after,450,100,-12,700)==450);
    CHECK(hcOffset(before,after,NAN,100,-12,700)==-12);
    CHECK(!hcPlan(mixed,2,440,1,out,&height) && !hcPlan(mixed,2,440,4,out,&height));
    CHECK(!hcPlan(mixed,2,0,2,out,&height) && !hcPlan(mixed,2,NAN,2,out,&height));
    CHECK(!hcPlan(NULL,2,440,2,out,&height) && !hcPlan(mixed,0,440,2,out,&height));
    CHECK(!hcPlan(mixed,1,440,2,NULL,&height) && !hcPlan(mixed,1,440,2,out,NULL));
    mixed[0].height=-1;
    CHECK(!hcPlan(mixed,2,440,2,out,&height));
    mixed[0].height=NAN;
    CHECK(!hcPlan(mixed,2,440,2,out,&height));
    mixed[0]=(HCItem){(HCRole)99,100};
    CHECK(!hcPlan(mixed,2,440,2,out,&height));
    mixed[0]=(HCItem){HCVideo,DBL_MAX};
    mixed[1]=(HCItem){HCSpacer,DBL_MAX};
    CHECK(!hcPlan(mixed,2,440,2,out,&height));
    puts("Home geometry passed (8192 layout cases, snapping, anchor restoration, bounds)");
    return 0;
}
