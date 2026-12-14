/* Ascendant experimental full-body IQM. Included after IQM matrix helpers.
 * asc_upper / asc_head start animation channels inherited by descendants.
 * Skeleton output is in model space, including animated scale.
 */
int R_IQMSetBlendPose(skel_t *skel, iqmData_t *data, int start[3], int end[3],
                     float front[3], vec3_t angles[3]) {
    float global[IQM_MAX_JOINTS * 12];
    float torsoReference[IQM_MAX_JOINTS * 12];
    float inversePelvis[12], attachment[12], targetAttachment[12], shift[3];
    float pelvisTarget[12], lowerCorrection[12], corrected[12];
    int pelvis = -1;
    int groups[IQM_MAX_JOINTS];
    const char *name;
    int i, j, k, parent, group, first, last, upper = -1, head = -1;
    float delta[3], pivot[3], aimed[12];
    float t, local[12], rotated[12], rotation[12], axis[3][3];
    iqmTransform_t pose;
    const iqmTransform_t *a, *b;
    if (!data || data->num_joints < 1 || data->num_joints > MAX_SKEL_BONES) return 0;
    Com_Memset(skel, 0, sizeof(*skel));
    skel->numBones = data->num_joints;
    name = data->jointNames;
    for (i=0; i<data->num_joints; i++, name += strlen(name)+1) {
        parent = data->jointParents[i];
        group = parent >= 0 ? groups[parent] : 0;
        if (!strcmp(name, "asc_upper")) { group = 1; upper = i; }
        if (!strcmp(name, "asc_head")) { group = 2; head = i; }
        if (!strcmp(name, "lower_pelvis")) pelvis = i;
        groups[i] = group;
        Q_strncpyz(skel->bones[i].name, name, sizeof(skel->bones[i].name));
        skel->bones[i].parent = parent;
        skel->bones[i].flags = group+1;
        if (data->num_poses && data->num_frames) {
            first = start[group] % data->num_frames; if(first<0) first += data->num_frames;
            last = end[group] % data->num_frames; if(last<0) last += data->num_frames;
            t = front[group]; if(t<0) t=0; if(t>1) t=1;
            a = &data->poses[first*data->num_poses+i];
            b = &data->poses[last*data->num_poses+i];
            for(j=0;j<3;j++) {
                pose.translate[j] = a->translate[j]*(1-t)+b->translate[j]*t;
                pose.scale[j] = a->scale[j]*(1-t)+b->scale[j]*t;
            }
            QuatSlerp(a->rotate,b->rotate,t,pose.rotate);
            JointToMatrix(pose.rotate,pose.scale,pose.translate,local);
            if((parent<0 || groups[parent]!=group) && group != 1) {
                AnglesToAxis(angles[group],axis);
                Com_Memset(rotation,0,sizeof(rotation));
                for(j=0;j<3;j++) for(k=0;k<3;k++) rotation[j*4+k]=axis[k][j];
                Matrix34Multiply(rotation,local,rotated);
                for(j=0;j<3;j++) rotated[j*4+3]=local[j*4+3];
                Com_Memcpy(local,rotated,sizeof(local));
            }
            if(parent>=0) Matrix34Multiply(global+parent*12,local,global+i*12);
            else Com_Memcpy(global+i*12,local,sizeof(local));
        } else Com_Memcpy(global+i*12,data->bindJoints+i*12,sizeof(local));
    }
    /* A retargeted asc_upper can carry the pelvis displacement of its source
     * frame despite being parented to asc_lower. Reconstruct that attachment
     * from the torso sample, then place it on the current locomotion pelvis.
     * Preserve the attack orientation; only transport the attachment position.
     * The same translation must reach all upper detail joints and tags. */
    if(upper >= 0 && pelvis >= 0 && data->num_poses && data->num_frames) {
        first=start[1] % data->num_frames; if(first<0) first+=data->num_frames;
        last=end[1] % data->num_frames; if(last<0) last+=data->num_frames;
        t=front[1]; if(t<0) t=0; if(t>1) t=1;
        for(i=0;i<data->num_joints;i++) {
            a=&data->poses[first*data->num_poses+i];
            b=&data->poses[last*data->num_poses+i];
            for(j=0;j<3;j++) {
                pose.translate[j]=a->translate[j]*(1-t)+b->translate[j]*t;
                pose.scale[j]=a->scale[j]*(1-t)+b->scale[j]*t;
            }
            QuatSlerp(a->rotate,b->rotate,t,pose.rotate);
            JointToMatrix(pose.rotate,pose.scale,pose.translate,local);
            parent=data->jointParents[i];
            if(parent>=0) Matrix34Multiply(torsoReference+parent*12,local,torsoReference+i*12);
            else Com_Memcpy(torsoReference+i*12,local,sizeof(local));
        }
        /* Full-body lateral clips already contain a turned/banked pelvis.
         * Mixing it with an upright attack torso twists a continuous mesh by
         * nearly ninety degrees before procedural aim even begins. Retain the
         * locomotion articulation relative to its pelvis, but use the attack
         * pelvis basis when composing split channels. Transport every lower
         * joint together, including independently baked skirt controllers. */
        Com_Memcpy(pelvisTarget,torsoReference+pelvis*12,sizeof(pelvisTarget));
        for(j=0;j<3;j++) pelvisTarget[j*4+3]=global[pelvis*12+j*4+3];
        Matrix34Invert(global+pelvis*12,inversePelvis);
        Matrix34Multiply(pelvisTarget,inversePelvis,lowerCorrection);
        for(i=0;i<data->num_joints;i++) {
            if(groups[i]!=0 || data->jointParents[i]<0) continue;
            Matrix34Multiply(lowerCorrection,global+i*12,corrected);
            Com_Memcpy(global+i*12,corrected,sizeof(corrected));
        }
        Matrix34Invert(torsoReference+pelvis*12,inversePelvis);
        Matrix34Multiply(inversePelvis,torsoReference+upper*12,attachment);
        Matrix34Multiply(global+pelvis*12,attachment,targetAttachment);
        for(j=0;j<3;j++) shift[j]=targetAttachment[j*4+3]-global[upper*12+j*4+3];
        for(i=0;i<data->num_joints;i++) if(groups[i]!=0)
            for(j=0;j<3;j++) global[i*12+j*4+3]+=shift[j];
    }
    /* One rigid model-space correction for the complete upper subtree.
     * Applying different transforms to baked parent/child joints changes bone
     * lengths and tears fitted meshes. A common transform preserves every
     * sampled upper-body relationship, including detail joints and tags.
     * Model space is intentional: imported rigs may have a rotated root. */
    if(upper >= 0) {
        for(j=0;j<3;j++) pivot[j]=global[upper*12+j*4+3];
        AnglesToAxis(angles[1],axis);
        Com_Memset(rotation,0,sizeof(rotation));
        for(j=0;j<3;j++) for(k=0;k<3;k++) rotation[j*4+k]=axis[k][j];
        for(i=0;i<data->num_joints;i++) {
            if(groups[i]==0) continue;
            Matrix34Multiply(rotation,global+i*12,aimed);
            for(j=0;j<3;j++) delta[j]=global[i*12+j*4+3]-pivot[j];
            for(j=0;j<3;j++) {
                aimed[j*4+3]=pivot[j];
                for(k=0;k<3;k++) aimed[j*4+3]+=rotation[j*4+k]*delta[k];
            }
            Com_Memcpy(global+i*12,aimed,sizeof(aimed));
        }
    }
    for(i=0;i<data->num_joints;i++) {
        for(j=0;j<3;j++) {
            skel->bones[i].origin[j]=global[i*12+j*4+3];
            for(k=0;k<3;k++) skel->bones[i].axis[k][j]=global[i*12+j*4+k];
        }
    }
    return skel->numBones;
}

static void IQM_SkinMatrices(iqmData_t *data,const skel_t *skel,float *out) {
    int joint,row,col;
    float global[12];
    const skelBone_t *bone;
    for(joint=0;joint<data->num_joints;joint++) {
        bone=&skel->bones[joint];
        for(row=0;row<3;row++) {
            for(col=0;col<3;col++) global[row*4+col]=bone->axis[col][row];
            global[row*4+3]=bone->origin[row];
        }
        Matrix34Multiply(global,data->invBindJoints+joint*12,out+joint*12);
    }
}
