#ifndef PLAYER_ANALYZER_H
#define PLAYER_ANALYZER_H

#define MAX_NAME_LENGTH 50
#define TEAM_COUNT 10
#define MAX_PLAYERS_PER_TEAM 50
#define NO_LIMIT 1000000000

typedef enum {
    BATSMAN = 1,
    BOWLER = 2,
    ALL_ROUNDER = 3
} Role;

typedef struct {
    int playerId;
    char name[MAX_NAME_LENGTH + 1];
    char teamName[MAX_NAME_LENGTH + 1];
    Role role;
    int totalRuns;
    float battingAverage;
    float strikeRate;
    int wickets;
    float economyRate;
    float performanceIndex;
} Player;

typedef struct PlayerNode {
    Player data;
    struct PlayerNode *next;
} PlayerNode;

typedef struct SortedNode {
    PlayerNode *player;
    struct SortedNode *next;
} SortedNode;

typedef struct {
    int teamId;
    char name[MAX_NAME_LENGTH + 1];
    int totalPlayers;
    float averageBattingStrikeRate;
    PlayerNode *players;
    PlayerNode *playersTail;
    SortedNode *roleHeads[4];
} Team;

typedef struct OutputNode {
    Player *player;
    struct OutputNode *next;
} OutputNode;


int initializeTeams(void);
void addPlayer(void);
void displayTeamPlayers(void);
void displayTeamsByStrikeRate(void);
void displayTopKPlayers(void);
void displayAllPlayersOfRole(void);
void displayMenu(void);
void freeAllMemory(void);

#endif