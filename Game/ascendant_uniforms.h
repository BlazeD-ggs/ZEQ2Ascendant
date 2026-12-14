#ifndef ASCENDANT_UNIFORMS_H
#define ASCENDANT_UNIFORMS_H
#define ASC_UNIFORM_PATH (MAX_QPATH * 2)

typedef struct {
 char folder[ASC_UNIFORM_PATH];
 char character[MAX_QPATH]; /* Parent or the character named by uniform.cfg. */
 qboolean linked;
} ascUniform_t;

qboolean Asc_UniformId(const char *id);
qboolean Asc_UniformOnlyChange(const char *previous, const char *next);
qboolean Asc_UniformExists(const char *path);
qboolean Asc_UniformRootFile(const ascUniform_t *uniform, const char *file, char *path);
qboolean Asc_UniformTierFile(const ascUniform_t *uniform, int tier, const char *file, char *path);
void Asc_ResolveUniform(ascUniform_t *uniform, const char *model, const char *skin);
void Asc_ResolveUniformIdentity(ascUniform_t *uniform, const char *identity);
qboolean Asc_UniformPart(const ascUniform_t *uniform, int tier, const char *part, char *path);
qboolean Asc_UniformSegmented(const ascUniform_t *uniform, int tier);
qboolean Asc_UniformChangesGameplay(const ascUniform_t *uniform);

#endif
