// Ghost Echoes as a CLAP plugin: the unchanged MPC plugin code (src/GhostEchoes.cpp) run by mpc_clap.h.
#include "mpc_plugin.h"

#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(C) using MpcClapPluginClass = C;   // (no VST2 entry point in the CLAP build)
#include "GhostEchoes.cpp"

#define MPC_CLAP_ID "com.echoscape.ghost-echoes"
#define MPC_CLAP_NAME "Ghost Echoes"
#define MPC_CLAP_VENDOR "ECHOSCAPE"
#define MPC_CLAP_URL "https://github.com/Echoscape/GHOST-ECHOES-MPC-VST"
#define MPC_CLAP_VERSION "1.1.0"
#define MPC_CLAP_DESCRIPTION "16 tempo-synced delays from clean to chaotic, with Speed, Feedback and a Link mode to chain them."
#include "mpc_clap.h"
