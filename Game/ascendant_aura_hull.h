#ifndef ASCENDANT_AURA_HULL_H
#define ASCENDANT_AURA_HULL_H

/* Shared spike hull for combat and model previews. */
/*
=======================
CG_Aura_MarkRootPoint
=======================
  Marks a point as the aura's root point. The root point is the point that is placed
  furthest away from the tail. It is where the aura 'opens up'.
*/
static void CG_Aura_MarkRootPoint( auraState_t *state){
	vec3_t	prjPoint;
	float	maxDist, newDist;
	int		i;

    // NOTE:
	// The root point is the point that is placed furthest down the aura.
	// This means the distance between the tail point and the root point's projection
	// onto the tail axis is maximal.

	maxDist = 0;
	for(i = 0;i < state->convexHullCount;i++){
		// Project the point onto the tail axis
		ProjectPointOnLine( state->convexHull[i].pos_world, state->origin, state->tailPos, prjPoint);

		// Measure the distance and copy over the projection of the point
		// as the new root if it's further away.
		newDist = Distance( prjPoint, state->tailPos);
		if(newDist > maxDist){
			maxDist = newDist;
			VectorCopy( prjPoint, state->rootPos);
		}
	}

	// HACK:
	// Nudge the root away a bit to account for the expansion
	// of the aura through the hull normals.
	{
		vec3_t tailDir;

		VectorSubtract( state->tailPos, state->origin, tailDir);
		VectorNormalize( tailDir);
		VectorMA( state->rootPos, -4.8f, tailDir, state->rootPos);
	}
}


/*
====================
CG_Aura_QSortAngle
====================
  Quicksort by ascending angles
*/
static void CG_Aura_QSortAngle( auraTag_t *points, float* angles, int lowbound, int highbound){
	int			low, high;
	float		mid;
	auraTag_t	tempPoint;
	float		tempAngle;

	if (lowbound < 0 || highbound >= MAX_AURATAGS + 1 || lowbound >= highbound) return;
	low = lowbound;
	high = highbound;
	mid = angles[(low + high) / 2];
	if (Q_isnan(mid)) return;

	do{
		while(low <= highbound && angles[low] < mid) low++;
		while(high >= lowbound && angles[high] > mid) high--;

		if(low <= high){
			// swap points
			tempPoint = points[low];
			points[low] = points[high];
			points[high] = tempPoint;

			// swap angles
			tempAngle = angles[low];
			angles[low] = angles[high];
			angles[high] = tempAngle;

			low++;
			high--;
		}

	} while(!(low > high));

	if(high > lowbound) CG_Aura_QSortAngle( points, angles, lowbound, high);
	if(low < highbound) CG_Aura_QSortAngle( points, angles, low, highbound);	
}


/*
===========================
CG_Aura_ArrangeConvexHull
===========================
  Rearranges *points to contain its convex hull in the first *nr_points points.
*/
static qboolean CG_Aura_ArrangeConvexHull( auraTag_t *points, int *nr_points){
	float		angles[MAX_AURATAGS + 1];// +1 for tail
	int			amount, index, pivotIndex;
	auraTag_t	pivot;
	auraTag_t	behind, infront;
	qboolean	rightTurn;
	auraTag_t	vecPoint;
	auraTag_t	buffer[MAX_AURATAGS + 1];
	float		length;
	

	amount = *nr_points;	
	if (amount > MAX_AURATAGS + 1) return qfalse;

	if(amount == 3) return qtrue;// Already a convex hull
	if(amount <  3){
		return qfalse;
	}

	pivotIndex = 0;
	// Find pivot point, which is known to be on the hull.
	// Point with lowest y - if there are multiple, point with highest x.
	for(index = 1;index < amount;index++){

		if(points[index].pos_screen[1] < points[pivotIndex].pos_screen[1]){
			pivotIndex = index;

		} else if(points[index].pos_screen[1] == points[pivotIndex].pos_screen[1]){
			
			if (points[index].pos_screen[0] > points[pivotIndex].pos_screen[0]){
				pivotIndex = index;
			}
		}
	}

	// Put pivot into seperate variable and remove from array.
	pivot = points[pivotIndex];
	points[pivotIndex] = points[amount - 1];
	amount--;

	// Calculate angle to pivot for each point in the array.
    for(index = 0;index < amount;index++){
 
		// point vector
		vecPoint.pos_screen[0] = pivot.pos_screen[0] - points[index].pos_screen[0];
		vecPoint.pos_screen[1] = pivot.pos_screen[1] - points[index].pos_screen[1];
    
		// reduce to a unit-vector - length 1
		/* Coincident projected tags must not create a 0/0 sort key. */
		length = Q_hypot(vecPoint.pos_screen[0], vecPoint.pos_screen[1]);
		angles[index] = length > 0.0001f ? vecPoint.pos_screen[0] / length : 0.0f;
		if (Q_isnan(angles[index])) angles[index] = 0.0f;
	}

	// Sort the points by angle.
	CG_Aura_QSortAngle(points, angles, 0, amount - 1);

	// Step through array to remove points that are not p of the convex hull.
	index = 1;

	do{
		 // Assign points behind and in front of current point.
		if(index == 0){
			rightTurn = qtrue;
		} else{
			behind = points[index - 1];

			if(index == (amount - 1)){
				infront = pivot;
			} else{
				infront = points[index + 1];
			}

			// Work out if we are making a right or left turn using vector product.
			if(( (behind.pos_screen[0]  - points[index].pos_screen[0]) * (infront.pos_screen[1] - points[index].pos_screen[1]) -
				   (infront.pos_screen[0] - points[index].pos_screen[0]) * (behind.pos_screen[1] - points[index].pos_screen[1])) < 0){
				rightTurn = qtrue;
			}else{
				rightTurn = qfalse;
			}
		}

		if(rightTurn){
			// point is currently considered part of the hull
			index++;
		} else{
			// point is not part of the hull

			// remove point from convex hull
			if(index == (amount - 1)){
				amount--;
			} else{
				// move everything after the current value one step forward
				memcpy( buffer, &points[index + 1], sizeof(auraTag_t) * (amount - index - 1));
				memcpy( &points[index], buffer, sizeof(auraTag_t) * (amount - index - 1));
				amount--;
			}

			// backtrack to previous point
			index--;
		}

	} while(!(index == (amount - 1)));
	
	// add pivot back into points array
	points[amount] = pivot;
	amount++;

	*nr_points = amount;
	return qtrue;
}


/*
===========================
CG_Aura_SetHullAttributes
===========================
  Set segment lengths, normals, circumference, etc.
*/
static void CG_Aura_SetHullAttributes( auraState_t *state, const vec3_t camera){
	int		index, behind, infront;
	vec3_t	line_behind, line_infront, viewLine;
	vec3_t	temp_behind, temp_infront;
	float	circumference;

	auraTag_t *points;
	int nr_points;

	points = state->convexHull;
	nr_points = state->convexHullCount;

	circumference = 0.0f;

	for(index = 0;index < nr_points;index++){
		
		// Set successor and predeccessor
		if(index == 0){
			behind = nr_points - 1;
			infront = index + 1;
		} else if(index == nr_points - 1){
			behind = index - 1;
			infront = 0;
		} else{
			behind = index - 1;
			infront = index + 1;
		}

		VectorSubtract( points[index].pos_world, camera, viewLine);

		// Calculate the normal
		VectorSubtract( points[index].pos_world, points[behind].pos_world,  line_behind );
		VectorSubtract( points[infront].pos_world, points[index].pos_world, line_infront);

		VectorNormalize( line_behind );
		circumference += (points[index].length = VectorNormalize( line_infront));

		CrossProduct( line_behind, viewLine, temp_behind);
		CrossProduct( line_infront, viewLine, temp_infront);
		if(!VectorNormalize(temp_behind)){
			viewLine[2] += 0.1f;
			CrossProduct( line_behind, viewLine, temp_behind);
			VectorNormalize(temp_behind);
			viewLine[2] -= 0.1f;
		}
		
		if(!VectorNormalize(temp_infront)){
			viewLine[2] += 0.1f;
			CrossProduct( line_infront, viewLine, temp_infront);
			VectorNormalize(temp_infront);
			viewLine[2] -= 0.1f;
		}
		
		VectorAdd( temp_behind, temp_infront, points[index].normal);
		VectorNormalize( points[index].normal);
	}

	state->convexHullCircumference = circumference;
}


// Some constants needed for rendering.
// FIXME: Should become dynamic, but NR_AURASPIKES may pose a problem with allocation of poly buffer.
#define NR_AURASPIKES           50
#define AURA_FLATTEN_NORMAL		0.75f
#define AURA_ROOTCUTOFF_FRAQ	0.80f
#define AURA_ROOTCUTOFF_DIST	7.00f

/*
===================
CG_Aura_DrawSpike
===================
  Draws the polygons for one aura spike
*/
static void CG_Aura_DrawSpike (vec3_t start, vec3_t end, float width, qhandle_t shader, vec4_t RGBModulate,
 const vec3_t camera, void (*addQuad)(qhandle_t, polyVert_t *)){
	vec3_t line, offset, viewLine;
	polyVert_t verts[4];
	float len;
	int i, j;
	
	VectorSubtract (end, start, line);
	VectorSubtract (start, camera, viewLine);
	CrossProduct (viewLine, line, offset);
	len = VectorNormalize (offset);
	
	if (!len){
		return;
	}
	
	VectorMA (end, -width, offset, verts[0].xyz);
	verts[0].st[0] = 1;
	verts[0].st[1] = 0;
	VectorMA (end, width, offset, verts[1].xyz);
	verts[1].st[0] = 0;
	verts[1].st[1] = 0;
	VectorMA (start, width, offset, verts[2].xyz);
	verts[2].st[0] = 0;
	verts[2].st[1] = 1;
	VectorMA (start, -width, offset, verts[3].xyz);
	verts[3].st[0] = 1;
	verts[3].st[1] = 1;
	
	for (i = 0;i < 4;i++){
		for (j = 0;j < 4;j++){
			verts[i].modulate[j] = 255 * RGBModulate[j];
		}
	}

	trap_R_AddPolyToScene( shader, 4, verts);
}


/*
==========================
CG_Aura_LerpSpikeSegment
==========================
  Lerps the position the aura spike should have along a segment of the convex hull
*/
static void CG_Aura_LerpSpikeSegment( auraState_t *state, int spikeNr, int *start, int *end, float *progress_pct){
	float length_pos, length_sofar;
	int i, j;

	// Map i onto the circumference of the convex hull.
	length_pos = state->convexHullCircumference *((float)spikeNr / (float)(NR_AURASPIKES - 1));
				
	// Find the segment we are in right now.
	length_sofar = 0;
	for(i = 0;i < state->convexHullCount-1 && length_sofar + state->convexHull[i].length < length_pos;i++){
		length_sofar += state->convexHull[i].length;
	}
	j = i + 1;
	if(j == state->convexHullCount){
		j = 0;
	}

	// Return found values.
	*start = i;
	*end = j;
	*progress_pct = state->convexHull[i].length > 0 ? (length_pos - length_sofar) / state->convexHull[i].length : 0;
}


/*
==============
CG_LerpSpike
==============
  Lerps one spike in the aura
*/
static void CG_LerpSpike( auraState_t *state, const auraConfig_t *config, int spikeNr, float alphaModulate,
 const vec3_t camera, int time, qboolean modern, void (*addQuad)(qhandle_t, polyVert_t *)){
	int start, end;
	float progress_pct;
	vec3_t viewLine;

	
	vec3_t lerpPos, lerpNormal, lerpDir, endPos, basePos;
	float lerpTime, lerpModulate, lerpBorder, baseBorder, lerpSize;
	vec4_t lerpColor;

	vec3_t edge, tailDir, tempVec;

	// Decide on which type of spike to use.
	if(!( spikeNr % 3)){
		lerpTime =(time % 400) / 400.0f;
		lerpSize = 14.0f * (1 + lerpTime);
		lerpBorder = 2.5f * (1.75f + lerpTime);
		baseBorder = 2.5f * 1.75f;

	} else if(!( spikeNr % 2)){
		lerpTime = (( time + 200) % 400) / 400.0f;
		lerpSize = 12.0f * (1 + lerpTime);
		lerpBorder = 3.0f * (1.75f + lerpTime);
		baseBorder = 3.0f * 1.75f;

	} else{
		lerpTime =(time % 500) / 500.0f;
		lerpSize = 10.0f * (1 + lerpTime);
		lerpBorder = 2.75f * (1.75f + lerpTime);
		baseBorder = 2.75f * 1.75f;
	}
	lerpModulate = -4 * lerpTime * lerpTime + 4 * lerpTime;
 if(modern){lerpSize*=.8f;lerpBorder*=.7f;baseBorder*=.7f;}

	// NOTE: Prepared for a cvar switch between additive and
	//       blended aura.
	if(0){
		lerpColor[0] = config->auraColor[0] * lerpModulate * alphaModulate;
		lerpColor[1] = config->auraColor[1] * lerpModulate * alphaModulate;
		lerpColor[2] = config->auraColor[2] * lerpModulate * alphaModulate;
		lerpColor[3] = 1.0f;
	} else{
		lerpColor[0] = config->auraColor[0];
		lerpColor[1] = config->auraColor[1];
		lerpColor[2] = config->auraColor[2];
		lerpColor[3] = lerpModulate * alphaModulate;
	}

	// Get our position in the hull
	CG_Aura_LerpSpikeSegment( state, spikeNr, &start, &end, &progress_pct);

	// Lerp the position using the stored normal to expand the aura a bit
	VectorSet( lerpNormal, 0.0f, 0.0f, 0.0f);
	VectorMA( lerpNormal, 1.0f - progress_pct, state->convexHull[start].normal, lerpNormal);
	VectorMA( lerpNormal, progress_pct, state->convexHull[end].normal, lerpNormal);
	VectorNormalize(lerpNormal);

	VectorSubtract( state->convexHull[end].pos_world, state->convexHull[start].pos_world, edge);
	VectorMA( state->convexHull[start].pos_world, progress_pct, edge, lerpPos);
	VectorMA( lerpPos, baseBorder, lerpNormal, basePos);
	VectorMA( lerpPos, lerpBorder, lerpNormal, lerpPos);
	

	// Create the direction
	VectorSubtract( lerpPos, state->rootPos, lerpDir);
		
	// Flatten the direction a bit so it doesn't point to the tip too drasticly.
	VectorSubtract( state->tailPos, state->origin, tailDir);
	VectorPllComponent( lerpDir, tailDir, edge);
	VectorScale( edge, AURA_FLATTEN_NORMAL, edge);
	VectorSubtract( lerpDir, edge, lerpDir);
	VectorNormalize( lerpDir);

	// Set the viewing direction
	VectorSubtract( lerpPos, camera, viewLine);
	VectorNormalize( viewLine);

	// Don't display this spike if it would be travelling into / out of
	// the screen too much: It is part of the blank area surrounding the root.
	CrossProduct( viewLine, lerpDir, tempVec);
	if(VectorLength(tempVec) < AURA_ROOTCUTOFF_FRAQ){

		// Only disallow drawing if it's actually a segment originating
		// from close enough to the root.
		if(Distance( basePos, state->rootPos) < AURA_ROOTCUTOFF_DIST){
			return;
		}
	}

	VectorMA( lerpPos, lerpBorder, lerpDir, lerpPos);
	VectorMA( lerpPos, lerpSize, lerpDir, endPos);
	CG_Aura_DrawSpike( lerpPos, endPos, lerpSize / 1.25f, config->auraShader, lerpColor, camera, addQuad);
}


#endif
