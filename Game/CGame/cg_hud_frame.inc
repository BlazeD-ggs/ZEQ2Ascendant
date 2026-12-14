/* Code-native frame: separate portrait, charge/header, power and mobility
 * channels. Fits the same 288x72 virtual-space footprint as the old texture. */
static void CG_DrawAscendantHUDFrame(int x,int y) {
	vec4_t body={0.012f,0.025f,0.065f,0.94f};
	vec4_t inset={0.025f,0.065f,0.12f,0.98f};
	vec4_t cyan={0.06f,0.72f,1.0f,1};
	vec4_t blue={0.04f,0.25f,0.52f,1};
	vec4_t gold={1.0f,0.66f,0.12f,1};
	CG_FillRect(x+2,y+18,282,54,body);
	CG_FillRect(x+8,y+14,268,4,blue);
	CG_FillRect(x+58,y+14,206,2,cyan);
	CG_FillRect(x+264,y+14,12,2,gold);
	CG_DrawRect(x+2,y+18,282,54,1,blue);
	CG_FillRect(x+2,y+22,2,44,cyan);
	CG_FillRect(x+284,y+24,3,40,blue);
	CG_FillRect(x+60,y+40,202,18,inset);
	CG_DrawRect(x+60,y+40,202,18,1,cyan);
	CG_FillRect(x+60,y+58,202,12,body);
	CG_FillRect(x+60,y+70,192,2,cyan);
	CG_FillRect(x+252,y+70,10,2,gold);
	CG_FillRect(x+4,y+20,54,52,inset);
	CG_DrawRect(x+4,y+20,54,52,1,cyan);
}
