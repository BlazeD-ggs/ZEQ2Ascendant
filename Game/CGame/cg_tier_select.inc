static const char *CG_TierDisplayName(const clientInfo_t *ci, int index) {
	static const char *gokuNames[] = {"Base form", "Kaioken", "SSJ", "SSJ2", "SSJ3"};
	const char *name = ci->tierConfig[index].name;
	if (name[0] && strcmp(name, ":") && Q_stricmp(name, "Normal")) return name;
	if (!Q_stricmp(ci->modelName, "goku") && index < ARRAY_LEN(gokuNames)) {
		return CG_LocalizedText(gokuNames[index]);
	}
	if (!index) return CG_LocalizedText("Base form");
	return va((char *)CG_LocalizedText("Form %d"), index + 1);
}

static ascHudRect_t CG_TierSelectionFrame(ascHudLayout_t layout) {
	const float scale = layout.scale;
	ascHudRect_t frame;
	frame.x = layout.player.x;
	frame.y = layout.player.y - 90 * scale;
	frame.w = 312 * scale;
	frame.h = 78 * scale;
	return frame;
}

static void CG_DrawTierSelection(void) {
	const playerState_t *ps = &cg.predictedPlayerState;
	const clientInfo_t *ci;
	const vec4_t socket = {0.015f, 0.034f, 0.059f, 1.0f};
	const vec4_t rail = {0.24f, 0.38f, 0.49f, 1.0f};
	const vec4_t pending = {0.48f, 0.57f, 0.65f, 1.0f};
	const vec4_t unavailable = {0.30f, 0.37f, 0.43f, 1.0f};
	const int visibleTiers = 5;
	const int elapsed = ps->powerLevel[plTierCharge];
	const int current = ps->powerLevel[plTierCurrent];
	const int reachable = ps->powerLevel[plTierSelectLimit] - 1;
	const qboolean descending = (ps->bitFlags & keyTierDown) != 0;
	const int floor = ps->powerLevel[plTierSelectFloor];
	const int lower = descending ? floor : current;
	ascHudLayout_t layout;
	ascHudRect_t frame;
	int last, selected, first, end, index;
	int segmentStart, segmentEnd;
	float scale, step, left, trackY, progress, x, fill;
	const char *status;
	const float *selectionColor;
	qboolean canRelease;

	if (elapsed <= 0 || current < 0 || reachable < current || reachable >= ASC_TIER_COUNT
		|| lower < 0 || lower > current || ps->clientNum < 0 || ps->clientNum >= MAX_CLIENTS
		|| (ps->pm_flags & PMF_FOLLOW)) return;
	ci = &cgs.clientinfo[ps->clientNum];
	last = descending ? current : reachable;
	while (!descending && last + 1 < ASC_TIER_COUNT && ci->tierConfig[last + 1].icon) ++last;
	selected = BG_TierReachedSteps(elapsed, descending);
	selected = (int)Com_Clamp(lower, reachable, current + (descending ? -selected : selected));
	canRelease = selected != current;
	selectionColor = canRelease ? ascHudGold : ascHudCyan;

	/* Show the selected form and its neighbors in a fixed-width rail. */
	first = lower;
	if (last - lower >= visibleTiers) {
		first = (int)Com_Clamp(lower, last - visibleTiers + 1, selected - 2);
	}
	end = first + visibleTiers - 1;
	if (end > last) end = last;

	layout = CG_CompactLayout(0);
	scale = layout.scale;
	frame = CG_TierSelectionFrame(layout);
	step = 61 * scale;
	left = frame.x + (frame.w - (end - first) * step) * 0.5f;
	trackY = frame.y + 68 * scale;
	if (ascHudTierSelector) CH_Pic(frame.x, frame.y, frame.w, frame.h, ascHudTierSelector);
	else CH_Fill(frame.x, frame.y, frame.w, frame.h, socket);

	if (canRelease) status = CG_LocalizedText(descending ? "Release to revert" : "Release to activate");
	else if (descending) status = CG_LocalizedText(current > floor ? "Keep holding to revert" : "Lowest form reached");
	else if (reachable > current) status = CG_LocalizedText("Keep holding");
	else if (last > current) status = CG_LocalizedText("More power needed");
	else status = CG_LocalizedText("Final form");
	CH_Text(frame.x + 16 * scale, frame.y + 6 * scale, 12 * scale, 115 * scale, 0,
		CG_TierDisplayName(ci, selected), selectionColor);
	CH_Text(frame.x + 219 * scale, frame.y + 7 * scale, 10 * scale, 158 * scale, 1,
		status, ascHudInk);

	if (end > first) {
		int traversed = abs(selected - current);
		segmentStart = BG_TierCheckpointTime(traversed, descending);
		segmentEnd = BG_TierCheckpointTime(traversed + 1, descending);
		progress = (descending ? selected > floor : selected < reachable)
			? Com_Clamp(0, 1, (float)(elapsed - segmentStart) / (segmentEnd - segmentStart)) : 0;
		fill = Com_Clamp(0, end - first, selected - first + (descending ? -progress : progress));
		CH_Fill(left, trackY, (end - first) * step, 2.5f * scale, rail);
		if (descending) CH_Fill(left + fill * step, trackY, (end - first - fill) * step, 2.5f * scale, ascHudCyan);
		else CH_Fill(left, trackY, fill * step, 2.5f * scale, ascHudCyan);
	}

	for (index = first; index <= end; ++index) {
		qboolean traversed = descending ? index > selected : index < selected;
		const float *edge = index == selected ? selectionColor : traversed ? ascHudCyan : rail;
		const float *tint = index == selected || traversed ? colorWhite : index <= reachable ? pending : unavailable;
		const float border = (index == selected ? 2.0f : 0.8f) * scale;
		qhandle_t icon = CG_TierPortrait(ci,index);
		x = left + (index - first) * step;
		CH_Fill(x - 20 * scale, frame.y + 29 * scale, 40 * scale, 30 * scale, edge);
		CH_Fill(x - 20 * scale + border, frame.y + 29 * scale + border,
			40 * scale - 2 * border, 30 * scale - 2 * border, socket);
		if (icon) {
			trap_R_SetColor(tint);
			trap_R_DrawStretchPic(x - 20 * scale + border, frame.y + 29 * scale + border,
				40 * scale - 2 * border, 30 * scale - 2 * border, 0, 0, 1, 1, icon);
			trap_R_SetColor(NULL);
		} else {
			CH_Text(x, frame.y + 39 * scale, 9 * scale, 30 * scale, 1, va("%d", index + 1), edge);
		}
		CH_Fill(x - 2.5f * scale, trackY - 2 * scale, 5 * scale, 6.5f * scale, edge);
	}
	if (first > lower) {
		CH_Text(frame.x + 7 * scale, frame.y + 41 * scale, 6 * scale, 7 * scale, 1, "<", ascHudCyan);
	}
	if (end < last) {
		CH_Text(frame.x + frame.w - 7 * scale, frame.y + 41 * scale, 6 * scale, 7 * scale, 1, ">", ascHudCyan);
	}
}
