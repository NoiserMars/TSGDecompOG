#ifndef ASURA_GUID_H
#define ASURA_GUID_H

// Engine reserved GUIDs. Message destinations that route instead of naming an entity, the unregistered GUID, and the
// GUID ranges for players, tool-created and game-created entities.
const unsigned int ASURA_GUID_SERVER = 0;
const unsigned int ASURA_GUID_CLIENT = 1;
const unsigned int ASURA_GUID_MY_CLIENT_ENTITIES = 2;
const unsigned int ASURA_GUID_PLAYER = 3;
const unsigned int ASURA_GUID_PLAYER_ONTHISMACHINE = 4;
const unsigned int ASURA_GUID_ALL_PLAYERS = 5;
const unsigned int ASURA_GUID_OTHER_PLAYERS = 6;
const unsigned int ASURA_GUID_ALL_MACHINES = 7;
const unsigned int ASURA_GUID_ALL_CLIENTMACHINES = 8;
const unsigned int ASURA_GUID_ALL_OTHER_CLIENTMACHINES = 9;
const unsigned int ASURA_GUID_OTHER_PLAYERS_CLIENTMACHINES = 10;
const unsigned int ASURA_GUID_PLAYERS_CLIENTMACHINE = 11;
const unsigned int ASURA_GUID_DIALOGUE_SPEAKER = 12;
const unsigned int ASURA_GUID_UNREGISTERED = 999;
const unsigned int ASURA_GUID_FIRSTPLAYER = 1000;
const unsigned int ASURA_GUID_CLIENT_START = 1000;
const unsigned int ASURA_GUID_CLIENT_END = 99999;
const unsigned int ASURA_GUID_TOOLSCREATEDENTITY_START = 100000;
const unsigned int ASURA_GUID_TOOLS_ENTITYFILE_START = 100000;
const unsigned int ASURA_GUID_TOOLS_ENTITYFILE_END = 949999;
const unsigned int ASURA_GUID_TOOLS_CUTSCENEFILE_START = 950000;
const unsigned int ASURA_GUID_TOOLS_CUTSCENEFILE_END = 989999;
const unsigned int ASURA_GUID_TOOLS_PROJECT_START = 990000;
const unsigned int ASURA_GUID_TOOLS_PROJECT_END = 999999;
const unsigned int ASURA_GUID_TOOLSCREATEDENTITY_END = 999999;
const unsigned int ASURA_GUID_GAMECREATEDENTITY_START = 1000000;

#endif
