static void CG_DrawRadarKO(float x,float y,qboolean friendly) {
    /* Fixed opaque symbol: independent of ki and distinct by shape/color. */
    CG_DrawStringExt(-1,(int)(x-3),(int)(y-4),friendly?"+":"X",
        friendly?colorGreen:colorRed,qtrue,qtrue,6,8,0);
}
