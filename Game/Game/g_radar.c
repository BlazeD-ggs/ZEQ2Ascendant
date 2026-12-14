#include "g_local.h"
#include "zeq_ai_dialogue.h"
#include "zeq_ai_team.h"

#define RADAR_UPDATE_TIME	1000 // Clear dead/hidden players promptly.
#define RADAR_HIDDEN_KI_PERCENT 5


radar_t g_playerOrigins[MAX_CLIENTS]; //global storage for player positions

/* Each recipient receives the same atomic snapshot geometry, but only allies
 * receive HELP flags. Hiding a marker in the renderer is not access control. */
static void ASC_RadarSendChunk(int offset,int count,int final) {
	int recipient,i,ordinal,properties;
	char entries[MAX_TOKEN_CHARS],entry[96],cmd[MAX_TOKEN_CHARS];
	for(recipient=0;recipient<level.maxclients && recipient<MAX_CLIENTS;recipient++) {
		gentity_t *viewer=&g_entities[recipient];
		if((viewer->r.svFlags & SVF_BOT) || !viewer->inuse || !viewer->client || viewer->client->pers.connected!=CON_CONNECTED) continue;
		entries[0]=0;ordinal=0;
		for(i=0;i<level.maxclients && i<MAX_CLIENTS;i++) {
			if(!g_playerOrigins[i].valid) continue;
			if(ordinal++<offset) continue;
			if(ordinal>offset+count) break;
			properties=g_playerOrigins[i].properties;
			if((properties & RADAR_HELP) && i!=recipient && !ZEQ_AI_AreAllies(viewer,&g_entities[i])) properties &= ~RADAR_HELP;
			Com_sprintf(entry,sizeof(entry)," %i,%i,%i,%i,%i,%i,%i,%i",g_playerOrigins[i].clientNum,
				g_playerOrigins[i].pl,g_playerOrigins[i].plMax,g_playerOrigins[i].team,properties,
				(int)ceil(g_playerOrigins[i].pos[0]),(int)ceil(g_playerOrigins[i].pos[1]),(int)ceil(g_playerOrigins[i].pos[2]));
			Q_strcat(entries,sizeof(entries),entry);
		}
		Com_sprintf(cmd,sizeof(cmd),"radar2 %i %i %i %i%s",level.time,offset,count,final,entries);
		trap_SendServerCommand(recipient,cmd);
	}
}

void G_RadarUpdateCS(void) {
	int i, sent_count, offset;
	qboolean knockout;
	gentity_t *ent;
	playerState_t *ps;
	char cmd[MAX_TOKEN_CHARS];	// make sure our command string is
	char entries[MAX_TOKEN_CHARS];
	char entry[96];
								// large enough for all the data

	// do we need to update the positions yet?
	if (level.time - level.lastRadarUpdateTime > RADAR_UPDATE_TIME) {
		//store the current time so we know when to update next
		level.lastRadarUpdateTime = level.time;

		//for each possible client
		
		memset(g_playerOrigins,0,sizeof(g_playerOrigins));
		for (i = 0; i < level.maxclients && i < MAX_CLIENTS; i++) {
			//get a pointer to the entity
			ent = g_entities + i;			

			//see if we have a valid entry
			knockout=ent->client && BG_TournamentIsKnockedOut(&ent->client->ps);
			if ( !ent->client || ent->client->pers.connected != CON_CONNECTED ) {
				g_playerOrigins[i].valid = qfalse;
			} else if ( !(ent->inuse) ) {
				g_playerOrigins[i].valid = qfalse;
			} else if( ent->client->sess.sessionTeam == TEAM_SPECTATOR
				|| (ent->client->ps.bitFlags & isDead)
				|| (!knockout && (G_SoarRadarHidden(ent)
				|| ( ent->client->ps.bitFlags & isUnconcious )
				|| ent->client->ps.powerLevel[plCurrent] <= 0
				|| ( ent->client->ps.powerLevel[plMaximum] > 0
					&& ent->client->ps.powerLevel[plCurrent]
					<= ent->client->ps.powerLevel[plMaximum]
						/ ( 100 / RADAR_HIDDEN_KI_PERCENT ) ) )) ) {
				g_playerOrigins[i].valid = qfalse;
			} else {
				// get the client's player info
				ps = &ent->client->ps;

				//get and store the client position and information
				VectorCopy( ps->origin, g_playerOrigins[i].pos );

				g_playerOrigins[i].pl = ps->powerLevel[plCurrent];
				g_playerOrigins[i].plMax = ps->powerLevel[plMaximum];
				g_playerOrigins[i].clientNum = ps->clientNum;

				g_playerOrigins[i].properties = 0;
				if(knockout) g_playerOrigins[i].properties=RADAR_KNOCKOUT;
				if(G_TopHelpActive(ent) || (!knockout && ZEQ_AI_DialogueHelpActive(ent)))
					g_playerOrigins[i].properties |= RADAR_HELP;
				if ( !knockout && (( ps->stats[stChargePercentPrimary] >= 50 ) || ( ps->stats[stChargePercentSecondary] >= 50 )) ) {
					g_playerOrigins[i].properties |= RADAR_WARN;
				}
				if ( !knockout && (( ps->eFlags & EF_AURA ) || ps->powerups[PW_BOOST]) ) {
					g_playerOrigins[i].properties |= RADAR_BURST;
				}

				g_playerOrigins[i].team = ps->persistant[ PERS_TEAM ];
				if ( g_playerOrigins[i].team >= TEAM_SPECTATOR ) {
					// mark as invalid entry for a spectator
					g_playerOrigins[i].valid = qfalse;
				
				} else {
					//mark as valid entry
					g_playerOrigins[i].valid = qtrue;

				}
			}
		} 

		//build the command string to send
		entries[0] = '\0';
		sent_count = 0;
		offset = 0;
		for( i = 0; i < level.maxclients && i < MAX_CLIENTS; i++ ) {
			//if weve got a valid entry then add the position to the command string
			if( g_playerOrigins[i].valid ) {
				Com_sprintf( entry, sizeof( entry ), " %i,%i,%i,%i,%i,%i,%i,%i",
					g_playerOrigins[i].clientNum,
					g_playerOrigins[i].pl,
					g_playerOrigins[i].plMax,
					g_playerOrigins[i].team,
					g_playerOrigins[i].properties,
					(int)ceil(g_playerOrigins[i].pos[0]),
					(int)ceil(g_playerOrigins[i].pos[1]),
					(int)ceil(g_playerOrigins[i].pos[2]) );
				if ( strlen( entries ) + strlen( entry ) + 64 >= sizeof( cmd ) ) {
					ASC_RadarSendChunk(offset,sent_count,0);
					offset+=sent_count; sent_count=0; entries[0]='\0';
				}
				Q_strcat( entries, sizeof( entries ), entry );
				sent_count++;
			}
		}
		ASC_RadarSendChunk(offset,sent_count,1);
    
		/*
		//finally broadcast the command
		trap_SendServerCommand( -1, cmd );
		*/
	}
}
