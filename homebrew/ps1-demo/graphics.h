typedef struct {u32 xy[3],depth,color,texture,object,face;} Polygon;
static Polygon polygons[160];static u32 polygonCount;
static u32 projected[10][8],depths[10][8];
static void packet(void){
    for(u32 i=0;i<1024;i++)task[i]=0;
    s32 s=sine[cameraYaw&255],c=sine[(cameraYaw+64)&255];
    right[0]=-c;right[1]=0;right[2]=s;up[0]=s/2;up[1]=887;up[2]=c/2;
    forward[0]=s*887/1024;forward[1]=-512;forward[2]=c*887/1024;
    Object* p=&objects[5];s32 target[3]={p->x,p->y,p->z};
    for(u32 j=0;j<3;j++)eye[j]=target[j]-forward[j]*cameraDistance;
    task[0]=0x3153524d;task[1]=1;task[2]=frame;task[3]=N;
    for(u32 j=0;j<3;j++){task[8+j]=eye[j];task[12+j]=target[j];task[16+j]=right[j];task[19+j]=up[j];task[22+j]=forward[j];}
    task[11]=cameraYaw&255;task[15]=240;task[25]=64;task[26]=100*Q;task[30]=frame;
    viewMatrix();polygonCount=0;
    for(u32 i=0;i<N;i++){
        Object* o=&objects[i];volatile u32* d=task+32+i*64;
        d[0]=i+1;d[1]=o->type;d[2]=o->x;d[3]=o->y;d[4]=o->z;d[5]=o->sx;d[6]=o->sy;d[7]=o->sz;
        d[8]=o->yaw;d[9]=o->color;d[10]=o->visible;d[11]=o->health;
        s32 sn=sine[o->yaw&255],cs=sine[(o->yaw+64)&255];
        for(u32 j=0;j<8;j++){
            s32 x=(j&1?128:-128)*o->sx/256,y=(j&2?128:-128)*o->sy/256,z=(j&4?128:-128)*o->sz/256;
            s32 wx=o->x+(x*cs+z*sn)/1024,wy=o->y+y,wz=o->z+(-x*sn+z*cs)/1024;
            d[16+j*3]=wx;d[17+j*3]=wy;d[18+j*3]=wz;
            projected[i][j]=transform(wx,wy,wz,&depths[i][j]);
        }
        if(!o->visible)continue;
        for(u32 j=0;j<12;j++){
            u32 ia=indices[j*3],ib=indices[j*3+1],ic=indices[j*3+2];
            if(depths[i][ia]<48||depths[i][ib]<48||depths[i][ic]<48)continue;
            s32 a=projected[i][ia],b=projected[i][ib],cc=projected[i][ic];
            s32 area=((s32)(short)b-(s32)(short)a)*((cc>>16)-(a>>16))-((s32)(short)cc-(s32)(short)a)*((b>>16)-(a>>16));
            if(area>=0)continue;
            u32 color=o->color,light=j<4?180:j<8?255:215;
            color=((color>>24)*light/255)|((((color>>16)&255)*light/255)<<8)|((((color>>8)&255)*light/255)<<16);
            polygons[polygonCount++]=(Polygon){{a,b,cc},depths[i][ia]+depths[i][ib]+depths[i][ic],color,i==9?1:i==5?2:0,i+1,j};
        }
    }
}
static u32 xy(u32 x,u32 y){return(x&65535)|(y<<16);}
static void fixtures(void){
    tripleFixture();
    /* Independent screen fixtures: never mislabeled as recovered world objects. */
    GP0=0x2000ffff;GP0=xy(8+frame%20,210);GP0=xy(18+frame%20,190);GP0=xy(28+frame%20,210);
    GP0=0x300000ff;GP0=xy(40,210);GP0=0x0000ff00;GP0=xy(50,190);GP0=0x00ff0000;GP0=xy(60,210);
    GP0=0x25000000;GP0=xy(70,210);GP0=(480u<<22)|0;GP0=xy(80,190);GP0=((2u<<7)|10u)<<16|7;GP0=xy(90,210);GP0=7u<<8;
    GP0=0x2d000000;GP0=xy(100,190);GP0=(480u<<22);GP0=xy(120,190);GP0=(11u<<16)|7;GP0=xy(100,210);GP0=7u<<8;GP0=xy(120,210);GP0=(7u<<8)|7;
    GP0=0xe100048c;GP0=0x65000000;GP0=xy(132,192);GP0=(480u<<22);GP0=xy(18,18); /* 8bpp CLUT sprite */
    GP0=0x620080ff;GP0=xy(160,192);GP0=xy(20,18); /* semi-transparent rectangle */
    if((frame/30)&1){GP0=0x6000ff80;GP0=xy(190,194);GP0=xy(14,14);} /* disappear/reappear */
    GP0=0x4000ffff;GP0=xy(214,192);GP0=xy(232,210); /* line */
    GP0=0xe1000400;
}
static void draw(void){
    while(!(REG(0x1f801070)&1)){}REG(0x1f801070)=~1u;
    packet();
    /* Painter order and an actual DMA linked list for all world polygons. */
    /* Large terrain polygons precede actors. This is the game's source-order
     * policy; modern Vulkan profiles independently use recovered world Z. */
    for(u32 i=1;i<polygonCount;i++){
        Polygon t=polygons[i];u32 j=i,tp=t.object==1?0:t.object<=4?1:t.object==5?2:3;
        while(j){Polygon* prev=&polygons[j-1];u32 pp=prev->object==1?0:prev->object<=4?1:prev->object==5?2:3;
            if(pp<tp||(pp==tp&&prev->depth>=t.depth))break;polygons[j]=*prev;j--;}
        polygons[j]=t;
    }
    GP0=0x022c2018;GP0=0;GP0=xy(320,240);
    u32 at=0;
    for(u32 i=0;i<polygonCount;i++){
        Polygon* p=&polygons[i];u32 count=p->texture?7:4;
        task[800+i]=p->object;
        u32 uv[3];for(u32 j=0;j<3;j++){u32 v=indices[p->face*3+j];
            u32 u=(v&(p->face<8?1:4))?7:0,t=(v&(p->face<4||p->face>=8?2:4))?0:7;uv[j]=u|(t<<8);}
        commands[at]=(count<<24)|(((u32)(commands+at+count+1))&0x1fffff);u32 start=at++;
        commands[at++]=(p->texture?0x25000000:0x20000000)|p->color;
        commands[at++]=p->xy[0];if(p->texture)commands[at++]=uv[0];
        commands[at++]=p->xy[1];if(p->texture)commands[at++]=(((2<<7)|(p->texture==2?13:10))<<16)|uv[1];
        commands[at++]=p->xy[2];if(p->texture)commands[at++]=uv[2];
        if(i+1==polygonCount)commands[start]=(count<<24)|0xffffff;
    }
    GP1=0x04000002;REG(0x1f8010f0)=0x07654b21;REG(0x1f8010a0)=0x20000;REG(0x1f8010a8)=0x01000401;
    while(REG(0x1f8010a8)&0x01000000){}
    /* Palette mutation is performed by the emulated program, not the host. */
    u16 palette[2]={0,((frame/60)&1)?0x03ff:0x7fe0};upload(0,480,2,1,palette);
    fixtures();
    telemetry[0]=0x3153524d;telemetry[1]=1;telemetry[2]=frame;telemetry[3]=collected;
    telemetry[4]=padBits;telemetry[5]=polygonCount;telemetry[6]=0;telemetry[7]=grounded;telemetry[8]=event;telemetry[9]=sequence;
    telemetry[11]=1;telemetry[12]=N;telemetry[13]=surface;telemetry[14]=vy;
    telemetry[15]=!objects[5].health?6:event==3?4:event==4?5:!grounded?(vy>0?2:3):(keys&0xf00)?1:0;
    for(u32 j=0;j<3;j++){telemetry[16+j]=eye[j];telemetry[19+j]=j==0?objects[5].x:j==1?objects[5].y:objects[5].z;}
    telemetry[22]=240;telemetry[23]=64;telemetry[24]=100*Q;telemetry[25]=cameraYaw&255;
    for(u32 i=0;i<N;i++){volatile u32* d=telemetry+32+i*16;Object* o=&objects[i];d[0]=i+1;d[1]=o->x;d[2]=o->y;d[3]=o->z;d[4]=o->yaw;d[5]=o->health;d[6]=o->visible;}
    telemetry[10]=frame;
}
