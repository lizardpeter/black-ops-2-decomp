// client/cl_keys.cpp, enhanced: what the console's keys need that the Store build dropped with them (P0026).
//
// The Store build has no console key handling, so none of its state: here, with the server's starting values (all
// in its .bss, zero), the input line's history position and the completion state Console_Key keeps between keys,
// and the console's character height (server 00D9703C, 16). Store build only.
#ifdef T6_STORE
#define KEYS_STATIC(name) __asm__("t6s@client/cl_keys.cpp@@" #name)

extern const char *s_completionString KEYS_STATIC(s_completionString);
extern char s_shortestMatch[1024] KEYS_STATIC(s_shortestMatch);
extern int s_matchCount KEYS_STATIC(s_matchCount);
extern int s_prefixMatchCount KEYS_STATIC(s_prefixMatchCount);
extern bool s_hasExactMatch KEYS_STATIC(s_hasExactMatch);
extern bool s_shouldCompleteCmd KEYS_STATIC(s_shouldCompleteCmd);
const char *s_completionString;
char s_shortestMatch[1024];
int s_matchCount;
int s_prefixMatchCount;
bool s_hasExactMatch;
bool s_shouldCompleteCmd;

int historyLine;      // 0122DDF0: the history line being shown
int nextHistoryLine;  // 0122E200: the next line the history writes
float g_console_char_height = 16.0f;
#endif
