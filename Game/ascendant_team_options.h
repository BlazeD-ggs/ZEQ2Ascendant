#ifndef ASCENDANT_TEAM_OPTIONS_H
#define ASCENDANT_TEAM_OPTIONS_H
/* Stable stored indices. Existing roster files keep auto/red/blue/green/free. */
const char *ASC_TeamToken(int index);
const char *ASC_TeamLabel(int index);
int ASC_ModeTeamCount(int mode,int powerTeams);
int ASC_ModeTeamAt(int mode,int powerTeams,int choice);
int ASC_ModeTeamChoice(int mode,int powerTeams,int stored);
#ifdef ASC_TEAM_OPTIONS_IMPLEMENTATION
const char *ASC_TeamToken(int index){
 static const char *tokens[]={"auto","red","blue","green","free","team_a","team_b","team_c","team_d","team_e","team_f","team_g","team_h"};
 return tokens[index>=0&&index<13?index:0];
}
const char *ASC_TeamLabel(int index){
 static const char *labels[]={"AUTO","RED","BLUE","GREEN","FREE","TEAM A","TEAM B","TEAM C","TEAM D","TEAM E","TEAM F","TEAM G","TEAM H"};
 return labels[index>=0&&index<13?index:0];
}
int ASC_ModeTeamCount(int mode,int powerTeams){
 if(mode==1)return 5; /* Struggle: free by default, then colors and auto */
 if(mode==2)return 4;
 if(mode==3)return 3;
 if(mode==5)return 9;
 if(mode==6)return (powerTeams<2?2:powerTeams>8?8:powerTeams)+1;
 return 1;
}
int ASC_ModeTeamAt(int mode,int powerTeams,int choice){
 int count=ASC_ModeTeamCount(mode,powerTeams);
 if(choice<0||choice>=count)choice=0;
 if(count==1)return 4;
 if(mode==1)return choice==0?4:choice==4?0:choice;
 if(mode==5||mode==6)return choice?choice+4:0;
 return choice;
}
int ASC_ModeTeamChoice(int mode,int powerTeams,int stored){
 int i;for(i=0;i<ASC_ModeTeamCount(mode,powerTeams);i++)if(ASC_ModeTeamAt(mode,powerTeams,i)==stored)return i;
 return 0;
}
#endif
#endif
