#ifndef ZEQ_AI_SERVER_H
#define ZEQ_AI_SERVER_H

void ZEQ_AI_ServerInit( void );
void ZEQ_AI_ServerFrame( void );
void ZEQ_AI_ServerRoundCompleted( void );
qboolean ZEQ_AI_ServerRotationPending( void );
void ZEQ_AI_ServerPublishTransitionCountdown( int finishTime );
qboolean ZEQ_AI_ServerApplyPendingTransition( void );
qboolean ZEQ_AI_ServerConsoleCommand( const char *command );
int ZEQ_AI_ServerLobbyTarget( void );

#endif
