/* Shared UI/CGame TTF text; uses Latin-1 and current screen scaling. */
static fontInfo_t ascRuntimeFont;
void ASC_FONT_INIT(void) {
    memset(&ascRuntimeFont,0,sizeof(ascRuntimeFont));
    trap_R_RegisterFont("interface/fonts/Oxanium-SemiBold.ttf",96,&ascRuntimeFont);
}
static float Asc_FontScale(void) {
    return ascRuntimeFont.glyphs['M'].height > 0 ? 20.0f/ascRuntimeFont.glyphs['M'].height : 1.0f;
}
static int Asc_FontWidth(const char *text) {
    float width=0, scale=Asc_FontScale();
    int code;
    while(*text) {
        if(Q_IsColorString(text)) {text+=2;continue;}
        /* Emit an explicit VM mask, not a narrowing unsigned-char conversion. */
        code=(*text++ & 255);
        width+=ascRuntimeFont.glyphs[code].xSkip*scale;
    }
    return (int)(width+0.5f);
}
static qboolean Asc_FontDraw(float x,float y,const char *text,const float *color,float sizeScale) {
    float scale;
    int code;
    glyphInfo_t *glyph;
    if(!ascRuntimeFont.glyphs['M'].glyph) return qfalse;
    scale=Asc_FontScale()*sizeScale;
    trap_R_SetColor(color);
    while(*text) {
        if(Q_IsColorString(text)) {text+=2;continue;}
        code=(*text++ & 255);
        glyph=&ascRuntimeFont.glyphs[code];
        if(glyph->glyph && glyph->imageWidth && glyph->imageHeight)
            trap_R_DrawStretchPic(x*ASC_FONT_SCALE_X,
                (y+20.0f*sizeScale-glyph->top*scale)*ASC_FONT_SCALE_Y,
                glyph->imageWidth*scale*ASC_FONT_SCALE_X,glyph->imageHeight*scale*ASC_FONT_SCALE_Y,
                glyph->s,glyph->t,glyph->s2,glyph->t2,glyph->glyph);
        x+=glyph->xSkip*scale;
    }
    trap_R_SetColor(NULL);
    return qtrue;
}

/* Fixed-column HUD/fields retain their layout, but sample high-res TTF glyphs. */
static qboolean Asc_FontChar(float x,float y,float width,float height,int ch) {
    glyphInfo_t *glyph;
    float scale;
    if(!ascRuntimeFont.glyphs['M'].glyph) return qfalse;
    glyph=&ascRuntimeFont.glyphs[ch & 255];
    scale=height/ascRuntimeFont.glyphs['M'].height;
    /* One scale for the entire line. Per-glyph fitting made wide letters
     * shorter than narrow letters, especially in fixed-column HUD labels. */
    if(ascRuntimeFont.glyphs['W'].imageWidth*scale>width)
        scale=width/ascRuntimeFont.glyphs['W'].imageWidth;
    x+=(width-glyph->xSkip*scale)*0.5f;
    if(glyph->glyph && glyph->imageWidth && glyph->imageHeight)
        trap_R_DrawStretchPic(x*ASC_FONT_SCALE_X,
            (y+height-glyph->top*scale)*ASC_FONT_SCALE_Y,
            glyph->imageWidth*scale*ASC_FONT_SCALE_X,glyph->imageHeight*scale*ASC_FONT_SCALE_Y,
            glyph->s,glyph->t,glyph->s2,glyph->t2,glyph->glyph);
    return qtrue;
}
