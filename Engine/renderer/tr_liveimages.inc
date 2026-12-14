/* Resize render targets in place: no additional hunk objects on each resize. */
void R_ResizeImage(image_t *image,int width,int height){
 if(!image)return;
 if(qglActiveTextureARB)GL_SelectTexture(image->TMU);GL_Bind(image);
 qglTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
 image->width=image->uploadWidth=width;image->height=image->uploadHeight=height;
 qglBindTexture(GL_TEXTURE_2D,0);glState.currenttextures[glState.currenttmu]=0;if(image->TMU)GL_SelectTexture(0);
}
void R_ResizeScreenImages(void){
 int w=1,h=1;while(w<glConfig.vidWidth)w*=2;while(h<glConfig.vidHeight)h*=2;
 if(tr.motionBlurImage&&w<=glConfig.maxTextureSize&&h<=glConfig.maxTextureSize)R_ResizeImage(tr.motionBlurImage,w,h);
}
void R_ReloadPicmipImages(void){
 int i,width,height,count=0;byte *pic;image_t *image;
 for(i=0;i<tr.numImages;i++){
  image=tr.images[i];if(!image->allowPicmip||image->imgName[0]=='*')continue;
  R_LoadImage(image->imgName,&pic,&width,&height);if(!pic)continue;
  if(qglActiveTextureARB)GL_SelectTexture(image->TMU);
  qglDeleteTextures(1,&image->texnum);glState.currenttextures[0]=glState.currenttextures[1]=0;GL_Bind(image);
  image->width=width;image->height=height;
  Upload32((unsigned*)pic,width,height,image->mipmap,image->allowPicmip,qfalse,&image->internalFormat,&image->uploadWidth,&image->uploadHeight);
  qglTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,image->wrapClampMode);qglTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,image->wrapClampMode);
  ri.Free(pic);qglBindTexture(GL_TEXTURE_2D,0);glState.currenttextures[glState.currenttmu]=0;if(image->TMU)GL_SelectTexture(0);count++;
 }
 ri.Printf(PRINT_ALL,"LIVE GRAPHICS: reuploaded %d textures in place\n",count);
}
void R_RefreshImageFiltering(void){
 int i;image_t *image;
 if(strstr(glConfig.extensions_string,"GL_EXT_texture_filter_anisotropic")){
  textureFilterAnisotropic=qtrue;qglGetIntegerv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&maxAnisotropy);
 }
 GL_TextureMode(r_textureMode->string);
 if(textureFilterAnisotropic)for(i=0;i<tr.numImages;i++){
  image=tr.images[i];if(qglActiveTextureARB)GL_SelectTexture(image->TMU);GL_Bind(image);
  qglTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,image->mipmap?(GLint)Com_Clamp(1,maxAnisotropy,r_ext_max_anisotropy->integer):1);
 }
 if(qglActiveTextureARB)GL_SelectTexture(0);
}
