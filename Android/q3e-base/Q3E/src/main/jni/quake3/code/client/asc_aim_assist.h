/* Ascendant Android soft aim: degrees and seconds, independent of FPS. */
static float ASC_AimStep(float error, float manual, float dt, float strength) {
    float step, limit;
    if (!(error > -6.0f && error < 6.0f) || !(strength > 0.0f) ||
        !(dt > 0.0f) || manual * error < -0.001f ||
        manual > 0.75f || manual < -0.75f) return 0.0f;
    if (strength > 1.0f) strength = 1.0f;
    if (dt > 0.05f) dt = 0.05f;
    step = error * 3.0f * strength * dt;
    limit = 24.0f * strength * dt;
    if (step > limit) step = limit;
    if (step < -limit) step = -limit;
    return step;
}
