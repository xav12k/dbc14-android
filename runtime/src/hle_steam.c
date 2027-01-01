/* Steam, offline: the functions CSteamworks.dll and steam_api.dll export (all cdecl), found by name.
 *
 * What it does: answers "Steam is running, one local user, no network", so the game reaches its menus. Everything not
 * listed here returns 0 and is named once in the log.
 * DLC is reported as installed when Steam's own list of the player's downloads says so (below).
 * What it does not do: talk to Steam, or own anything on the player's behalf.
 */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "hle.h"

/* ---- the player's DLC ----
 * Steam writes steamapps/appmanifest_564230.acf on the player's PC: which downloads of the game are installed, and for
 * each DLC's download the DLC's app id ("dlcappid"). The player copies that file along with the game: into the game's
 * folder, next to it, with the launcher's "Add DLC", or as it is on the PC (steamapps/common/<game>, the file in steamapps). Its text is
 * "key" "value" and "key" { ... }. */
#define APP 216260u                                            /* Don Bradman Cricket 14 */
static uint32_t owned[64];
static int nowned;

static int token(const char **p, char *out, size_t n) {       /* '"' (text in out), '{', '}' or 0 at the end */
    const char *q = *p;
    while (*q && *q != '"' && *q != '{' && *q != '}') q++;
    if (!*q) { *p = q; return 0; }
    int k = *q++;
    if (k == '"') {
        size_t l = 0;
        for (; *q && *q != '"'; q++) { if (*q == '\\' && q[1]) q++; if (l + 1 < n) out[l++] = *q; }
        out[l] = 0;
        if (*q) q++;
    }
    *p = q;
    return k;
}
int steam_manifest_dlc(const char *text, uint32_t *ids, int max);
int steam_manifest_dlc(const char *text, uint32_t *ids, int max) {        /* how many; -1: not this game's file */
    char key[256] = "", v[1024], path[8][64], off[1024] = "";
    int depth = 0, n = 0, have = 0, right = 0, k;
    const char *p = text;
    while ((k = token(&p, v, sizeof v))) {
        if (k == '{') { if (depth < 8) snprintf(path[depth], sizeof path[0], "%s", key); depth++; have = 0; continue; }
        if (k == '}') { if (depth) depth--; have = 0; continue; }
        if (!have) { snprintf(key, sizeof key, "%s", v); have = 1; continue; }
        have = 0;
        if (depth == 1 && !strcasecmp(key, "appid")) right = strtoul(v, NULL, 10) == APP;
        if (depth == 3 && !strcasecmp(path[1], "InstalledDepots") && !strcasecmp(key, "dlcappid") && n < max) ids[n++] = (uint32_t)strtoul(v, NULL, 10);
        if (!strcasecmp(key, "DisabledDLC")) snprintf(off, sizeof off, ",%s,", v);                 /* switched off in Steam */
    }
    if (!right) return -1;
    int m = 0;
    for (int i = 0; i < n; i++) {
        char t[16];
        snprintf(t, sizeof t, ",%u,", ids[i]);
        if (ids[i] && !strstr(off, t)) ids[m++] = ids[i];
    }
    return m;
}
static void find_dlc(void) {
    static const char *const at[] = {"", "", "/..", "/../.."};   /* our data first: the launcher's "Add DLC" puts it there */
    char p[1200];
    for (int i = 0; i < 4; i++) {
        snprintf(p, sizeof p, "%s%s/appmanifest_%u.acf", i ? g_game_dir : g_data_dir, at[i], APP);
        FILE *f = fopen(p, "rb");
        if (!f) continue;
        char *b = calloc(1, 1 << 18);
        if (b && fread(b, 1, (1 << 18) - 1, f)) { int n = steam_manifest_dlc(b, owned, 64); if (n >= 0) { nowned = n; fclose(f); free(b); fprintf(stderr, "usf: Steam: %d DLC packs in %s\n", n, p); return; } }
        free(b);
        fclose(f);
    }
    fprintf(stderr, "usf: Steam: no appmanifest_%u.acf with the game: no DLC\n", APP);
}
static int is_owned_dlc(uint32_t app) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, find_dlc);
    int ok = 0;
    for (int i = 0; i < nowned; i++) ok |= owned[i] == app;
    static uint32_t said[64];
    for (int i = 0; i < 64 && said[i] != app; i++) if (!said[i]) { said[i] = app; fprintf(stderr, "usf: Steam: DLC %u: %s\n", app, ok ? "installed" : "not installed"); break; }
    return ok;
}

static uint32_t yes(CPU *c, uint32_t a) { (void)a; c->edx = 0; return 1; }
static uint32_t no(CPU *c, uint32_t a) { (void)a; c->edx = 0; return 0; }
static uint32_t dlc(CPU *c, uint32_t a) { c->edx = 0; return (uint32_t)is_owned_dlc(ARG(0)); }
static uint32_t dlc_flat(CPU *c, uint32_t a) { c->edx = 0; return (uint32_t)is_owned_dlc(ARG(1)); }   /* (the interface comes first) */
static uint32_t steam_id(CPU *c, uint32_t a) { (void)a; c->edx = 0x01100001u; return 1; }        /* individual account 1 */
static uint32_t app_id(CPU *c, uint32_t a) { (void)a; c->edx = 0; return APP; }
static uint32_t text(const char *s) {
    static struct { const char *s; uint32_t p; } t[16];
    for (int i = 0; i < 16; i++) {
        if (t[i].s == s) return t[i].p;
        if (!t[i].s) { uint32_t p = gmalloc((uint32_t)strlen(s) + 1); memcpy(HOST(p), s, strlen(s) + 1); t[i].p = p; t[i].s = s; return p; }
    }
    return 0;
}
static uint32_t persona(CPU *c, uint32_t a) { (void)c; (void)a; return text("Player"); }
static uint32_t language(CPU *c, uint32_t a) { (void)c; (void)a; return text("english"); }
static uint32_t country(CPU *c, uint32_t a) { (void)c; (void)a; return text("US"); }
static uint32_t iface(CPU *c, uint32_t a) {                                                      /* an interface: only a handle, never looked into */
    static uint32_t p;
    (void)c; (void)a;
    if (!p) p = gcalloc(256);
    return p;
}

/* ---- the old C++ interfaces (SteamUser(), SteamApps()... return objects whose methods the game calls through their
 * vtables, thiscall: `this` in ecx, the callee pops its arguments). One table per interface, in vtable order, with the
 * bytes of arguments each method takes (Steamworks SDK 1.2x: SteamUser016/017, SteamFriends014, SteamUtils007,
 * STEAMAPPS006, STEAMUSERSTATS011, SteamMatchMaking009, SteamNetworking005). A method returning a CSteamID gets a hidden
 * pointer for the result (4 more bytes). ---- */
enum { K0, K1, KID, KNAME, KEMPTY, KENG, KUS, KAPP, KTIME, K64, KDLC, KDLCN, KDLCDATA, KSTAT, KACH, K255, KNEG, KOUT0 };
typedef struct { const char *name; uint8_t bytes, kind; } Meth;
static const Meth m_user[] = {{"GetHSteamUser", 0, K1}, {"BLoggedOn", 0, K1}, {"GetSteamID", 4, KID}, {"InitiateGameConnection", 28, K0},
    {"TerminateGameConnection", 8, K0}, {"TrackAppUsageEvent", 16, K0}, {"GetUserDataFolder", 8, K0}, {"StartVoiceRecording", 0, K0},
    {"StopVoiceRecording", 0, K0}, {"GetAvailableVoice", 12, K0}, {"GetVoice", 36, K0}, {"DecompressVoice", 24, K0},
    {"GetVoiceOptimalSampleRate", 0, K0}, {"GetAuthSessionTicket", 12, K0}, {"BeginAuthSession", 16, K0}, {"EndAuthSession", 8, K0},
    {"CancelAuthTicket", 4, K0}, {"UserHasLicenseForApp", 12, K0}, {"BIsBehindNAT", 0, K0}, {"AdvertiseGame", 16, K0},
    {"RequestEncryptedAppTicket", 8, K64}, {"GetEncryptedAppTicket", 12, K0}, {"GetGameBadgeLevel", 8, K0}, {"GetPlayerSteamLevel", 0, K0}, {NULL, 0, 0}};
static const Meth m_friends[] = {{"GetPersonaName", 0, KNAME}, {"SetPersonaName", 4, K64}, {"GetPersonaState", 0, K1}, {"GetFriendCount", 4, K0},
    {"GetFriendByIndex", 12, KID}, {"GetFriendRelationship", 8, K0}, {"GetFriendPersonaState", 8, K0}, {"GetFriendPersonaName", 8, KEMPTY},
    {"GetFriendGamePlayed", 12, K0}, {"GetFriendPersonaNameHistory", 12, KEMPTY}, {"GetPlayerNickname", 8, K0}, {"HasFriend", 12, K0},
    {"GetClanCount", 0, K0}, {"GetClanByIndex", 8, KID}, {"GetClanName", 8, KEMPTY}, {"GetClanTag", 8, KEMPTY}, {"GetClanActivityCounts", 20, K0},
    {"DownloadClanActivityCounts", 8, K64}, {"GetFriendCountFromSource", 8, K0}, {"GetFriendFromSourceByIndex", 16, KID}, {"IsUserInSource", 16, K0},
    {"SetInGameVoiceSpeaking", 12, K0}, {"ActivateGameOverlay", 4, K0}, {"ActivateGameOverlayToUser", 12, K0}, {"ActivateGameOverlayToWebPage", 4, K0},
    {"ActivateGameOverlayToStore", 8, K0}, {"SetPlayedWith", 8, K0}, {"ActivateGameOverlayInviteDialog", 8, K0}, {"GetSmallFriendAvatar", 8, K0},
    {"GetMediumFriendAvatar", 8, K0}, {"GetLargeFriendAvatar", 8, K0}, {"RequestUserInformation", 12, K0}, {"RequestClanOfficerList", 8, K64},
    {"GetClanOwner", 12, KID}, {"GetClanOfficerCount", 8, K0}, {"GetClanOfficerByIndex", 16, KID}, {"GetUserRestrictions", 0, K0},
    {"SetRichPresence", 8, K1}, {"ClearRichPresence", 0, K0}, {"GetFriendRichPresence", 12, KEMPTY}, {"GetFriendRichPresenceKeyCount", 8, K0},
    {"GetFriendRichPresenceKeyByIndex", 12, KEMPTY}, {"RequestFriendRichPresence", 8, K0}, {"InviteUserToGame", 12, K0}, {"GetCoplayFriendCount", 0, K0},
    {"GetCoplayFriend", 8, KID}, {"GetFriendCoplayTime", 8, K0}, {"GetFriendCoplayGame", 8, K0}, {"JoinClanChatRoom", 8, K64},
    {"LeaveClanChatRoom", 8, K0}, {"GetClanChatMemberCount", 8, K0}, {"GetChatMemberByIndex", 16, KID}, {"SendClanChatMessage", 12, K0},
    {"GetClanChatMessage", 28, K0}, {"IsClanChatAdmin", 16, K0}, {"IsClanChatWindowOpenInSteam", 8, K0}, {"OpenClanChatWindowInSteam", 8, K0},
    {"CloseClanChatWindowInSteam", 8, K0}, {"SetListenForFriendsMessages", 4, K0}, {"ReplyToFriendMessage", 12, K0}, {"GetFriendMessage", 24, K0},
    {"GetFollowerCount", 8, K64}, {"IsFollowing", 8, K64}, {"EnumerateFollowingList", 4, K64}, {NULL, 0, 0}};
static const Meth m_utils[] = {{"GetSecondsSinceAppActive", 0, K0}, {"GetSecondsSinceComputerActive", 0, K0}, {"GetConnectedUniverse", 0, K1},
    {"GetServerRealTime", 0, KTIME}, {"GetIPCountry", 0, KUS}, {"GetImageSize", 12, K0}, {"GetImageRGBA", 12, K0}, {"GetCSERIPPort", 8, K0},
    {"GetCurrentBatteryPower", 0, K255}, {"GetAppID", 0, KAPP}, {"SetOverlayNotificationPosition", 4, K0}, {"IsAPICallCompleted", 12, K0},
    {"GetAPICallFailureReason", 8, KNEG}, {"GetAPICallResult", 20, K0}, {"RunFrame", 0, K0}, {"GetIPCCallCount", 0, K0},
    {"SetWarningMessageHook", 4, K0}, {"IsOverlayEnabled", 0, K0}, {"BOverlayNeedsPresent", 0, K0}, {"CheckFileSignature", 4, K64},
    {"ShowGamepadTextInput", 20, K0}, {"GetEnteredGamepadTextLength", 0, K0}, {"GetEnteredGamepadTextInput", 8, K0}, {"GetSteamUILanguage", 0, KENG},
    {"IsSteamRunningInVR", 0, K0}, {NULL, 0, 0}};
static const Meth m_apps[] = {{"BIsSubscribed", 0, K1}, {"BIsLowViolence", 0, K0}, {"BIsCybercafe", 0, K0}, {"BIsVACBanned", 0, K0},
    {"GetCurrentGameLanguage", 0, KENG}, {"GetAvailableGameLanguages", 0, KENG}, {"BIsSubscribedApp", 4, KDLC}, {"BIsDlcInstalled", 4, KDLC},
    {"GetEarliestPurchaseUnixTime", 4, K0}, {"BIsSubscribedFromFreeWeekend", 0, K0}, {"GetDLCCount", 0, KDLCN}, {"BGetDLCDataByIndex", 20, KDLCDATA},
    {"InstallDLC", 4, K0}, {"UninstallDLC", 4, K0}, {"RequestAppProofOfPurchaseKey", 4, K0}, {"GetCurrentBetaName", 8, K0},
    {"MarkContentCorrupt", 4, K0}, {"GetInstalledDepots", 12, K0}, {"GetAppInstallDir", 12, K0}, {"BIsAppInstalled", 4, KDLC}, {NULL, 0, 0}};
static const Meth m_stats[] = {{"RequestCurrentStats", 0, K1}, {"GetStat", 8, KSTAT}, {"GetStat", 8, KSTAT}, {"SetStat", 8, K1}, {"SetStat", 8, K1},
    {"UpdateAvgRateStat", 16, K1}, {"GetAchievement", 8, KACH}, {"SetAchievement", 4, K1}, {"ClearAchievement", 4, K1},
    {"GetAchievementAndUnlockTime", 12, KACH}, {"StoreStats", 0, K1}, {"GetAchievementIcon", 4, K0}, {"GetAchievementDisplayAttribute", 8, KEMPTY},
    {"IndicateAchievementProgress", 12, K1}, {"GetNumAchievements", 0, K0}, {"GetAchievementName", 4, KEMPTY}, {"RequestUserStats", 8, K64},
    {"GetUserStat", 16, K0}, {"GetUserStat", 16, K0}, {"GetUserAchievement", 16, K0}, {"GetUserAchievementAndUnlockTime", 20, K0},
    {"ResetAllStats", 4, K1}, {"FindOrCreateLeaderboard", 12, K64}, {"FindLeaderboard", 4, K64}, {"GetLeaderboardName", 8, KEMPTY},
    {"GetLeaderboardEntryCount", 8, K0}, {"GetLeaderboardSortMethod", 8, K0}, {"GetLeaderboardDisplayType", 8, K0},
    {"DownloadLeaderboardEntries", 20, K64}, {NULL, 0, 0}};
static const Meth m_match[] = {{"GetFavoriteGameCount", 0, K0}, {"GetFavoriteGame", 28, K0}, {"AddFavoriteGame", 24, K0}, {"RemoveFavoriteGame", 20, K0},
    {"RequestLobbyList", 0, K64}, {"AddRequestLobbyListStringFilter", 12, K0}, {"AddRequestLobbyListNumericalFilter", 12, K0},
    {"AddRequestLobbyListNearValueFilter", 8, K0}, {"AddRequestLobbyListFilterSlotsAvailable", 4, K0}, {"AddRequestLobbyListDistanceFilter", 4, K0},
    {"AddRequestLobbyListResultCountFilter", 4, K0}, {"AddRequestLobbyListCompatibleMembersFilter", 8, K0}, {"GetLobbyByIndex", 8, KID},
    {"CreateLobby", 8, K64}, {"JoinLobby", 8, K64}, {"LeaveLobby", 8, K0}, {"InviteUserToLobby", 16, K0}, {"GetNumLobbyMembers", 8, K0},
    {"GetLobbyMemberByIndex", 16, KID}, {"GetLobbyData", 12, KEMPTY}, {"SetLobbyData", 16, K0}, {"GetLobbyDataCount", 8, K0},
    {"GetLobbyDataByIndex", 28, K0}, {"DeleteLobbyData", 12, K0}, {"GetLobbyMemberData", 20, KEMPTY}, {"SetLobbyMemberData", 16, K0},
    {"SendLobbyChatMsg", 16, K0}, {"GetLobbyChatEntry", 28, K0}, {"RequestLobbyData", 8, K0}, {"SetLobbyGameServer", 24, K0},
    {"GetLobbyGameServer", 20, K0}, {"SetLobbyMemberLimit", 12, K0}, {"GetLobbyMemberLimit", 8, K0}, {"SetLobbyType", 12, K0},
    {"SetLobbyJoinable", 12, K0}, {"GetLobbyOwner", 12, KID}, {"SetLobbyOwner", 16, K0}, {"SetLinkedLobby", 16, K0}, {NULL, 0, 0}};
static const Meth m_net[] = {{"SendP2PPacket", 24, K0}, {"IsP2PPacketAvailable", 8, KOUT0}, {"ReadP2PPacket", 20, K0}, {"AcceptP2PSessionWithUser", 8, K0},
    {"CloseP2PSessionWithUser", 8, K0}, {"CloseP2PChannelWithUser", 12, K0}, {"GetP2PSessionState", 12, K0}, {"AllowP2PPacketRelay", 4, K0},
    {"CreateListenSocket", 16, K0}, {"CreateP2PConnectionSocket", 20, K0}, {"CreateConnectionSocket", 12, K0}, {"DestroySocket", 8, K0},
    {"DestroyListenSocket", 8, K0}, {"SendDataOnSocket", 16, K0}, {"IsDataAvailableOnSocket", 8, K0}, {"RetrieveDataFromSocket", 16, K0},
    {"IsDataAvailable", 12, K0}, {"RetrieveData", 20, K0}, {"GetSocketInfo", 20, K0}, {"GetListenSocketInfo", 12, K0},
    {"GetSocketConnectionType", 4, K0}, {"GetMaxPacketSize", 4, K0}, {NULL, 0, 0}};

static uint32_t k_0(CPU *c, uint32_t a) { (void)a; c->edx = 0; return 0; }
static uint32_t k_1(CPU *c, uint32_t a) { (void)a; c->edx = 0; return 1; }
static uint32_t k_id(CPU *c, uint32_t a) { (void)c; W32(ARG(0), 1); W32(ARG(0) + 4, 0x01100001u); return ARG(0); }
static uint32_t k_eng(CPU *c, uint32_t a) { return language(c, a); }
static uint32_t k_empty(CPU *c, uint32_t a) { (void)c; (void)a; return text(""); }
static uint32_t k_time(CPU *c, uint32_t a) { (void)c; (void)a; return (uint32_t)time(NULL); }
static uint32_t k_255(CPU *c, uint32_t a) { (void)c; (void)a; return 255; }
static uint32_t k_neg(CPU *c, uint32_t a) { (void)c; (void)a; return 0xFFFFFFFFu; }
static uint32_t k_dlcn(CPU *c, uint32_t a) { (void)c; (void)a; is_owned_dlc(0); return (uint32_t)nowned; }
static uint32_t k_dlcdata(CPU *c, uint32_t a) {
    (void)c;
    int i = (int)ARG(0);
    is_owned_dlc(0);
    if (i < 0 || i >= nowned) return 0;
    if (ARG(1)) W32(ARG(1), owned[i]);
    if (ARG(2)) W8(ARG(2), 1);
    if (ARG(3) && (int)ARG(4) > 0) snprintf((char *)HOST(ARG(3)), ARG(4), "DLC %u", owned[i]);
    return 1;
}
static uint32_t k_stat(CPU *c, uint32_t a) { (void)c; if (ARG(1)) W32(ARG(1), 0); return 1; }
static uint32_t k_ach(CPU *c, uint32_t a) { (void)c; if (ARG(1)) W8(ARG(1), 0); return 1; }
static uint32_t k_out0(CPU *c, uint32_t a) { (void)c; if (ARG(0)) W32(ARG(0), 0); return 0; }
static const HleFn kinds[] = {[K0] = k_0, [K1] = k_1, [KID] = k_id, [KNAME] = persona, [KEMPTY] = k_empty, [KENG] = k_eng, [KUS] = country,
    [KAPP] = app_id, [KTIME] = k_time, [K64] = k_0, [KDLC] = dlc, [KDLCN] = k_dlcn, [KDLCDATA] = k_dlcdata, [KSTAT] = k_stat, [KACH] = k_ach,
    [K255] = k_255, [KNEG] = k_neg, [KOUT0] = k_out0};
static uint32_t cpp_iface(const char *name, const Meth *m) {
    int n = 0;
    while (m[n].name) n++;
    int slots = n + 40;                                        /* later methods: logged, nothing popped (see the log) */
    uint32_t vt = gcalloc(4u * (uint32_t)slots);
    for (int i = 0; i < slots; i++) {
        char label[96];
        if (i < n) snprintf(label, sizeof label, "%s::%s", name, m[i].name); else snprintf(label, sizeof label, "%s::slot%d (unknown)", name, i);
        W32(vt + 4u * (uint32_t)i, usf_thunk_fn(label, i < n ? kinds[m[i].kind] : NULL, i < n ? m[i].bytes / 4 : 0, CONV_STDCALL));
    }
    uint32_t o = gcalloc(64);
    W32(o, vt);
    fprintf(stderr, "usf: Steam: %s interface made (%d methods)\n", name, n);
    return o;
}
#define IFACE(fn, nm, tab) static uint32_t fn(CPU *c, uint32_t a) { static uint32_t o; (void)c; (void)a; if (!o) o = cpp_iface(nm, tab); return o; }
IFACE(i_user, "ISteamUser", m_user)
IFACE(i_friends, "ISteamFriends", m_friends)
IFACE(i_utils, "ISteamUtils", m_utils)
IFACE(i_apps, "ISteamApps", m_apps)
IFACE(i_stats, "ISteamUserStats", m_stats)
IFACE(i_match, "ISteamMatchmaking", m_match)
IFACE(i_net, "ISteamNetworking", m_net)

HleFn steam_proc(const char *name);
HleFn steam_proc(const char *name) {
    /* CSteamworks.dll: Init, ISteamApps_...; steam_api.dll: SteamAPI_Init, SteamAPI_ISteamApps_... with the interface as
     * first argument */
    static const struct { const char *n; HleFn f; } t[] = {
        {"InitSafe", yes}, {"Init", yes}, {"IsSteamRunning", yes}, {"IsRunning", yes}, {"GetHSteamUser", yes}, {"GetHSteamPipe", yes},
        {"ISteamUser_GetSteamID", steam_id}, {"ISteamUser_BLoggedOn", no}, {"ISteamUser_GetHSteamUser", yes},
        {"ISteamFriends_GetPersonaName", persona}, {"ISteamUtils_GetAppID", app_id}, {"ISteamUtils_GetIPCountry", country},
        {"ISteamUtils_GetSteamUILanguage", language}, {"ISteamApps_GetCurrentGameLanguage", language},
        {"ISteamApps_GetAvailableGameLanguages", language}, {"ISteamApps_GetAppOwner", steam_id}, {"ISteamApps_BIsSubscribed", yes},
        {"SteamInternal_CreateInterface", iface}, {"SteamInternal_FindOrCreateUserInterface", iface}, {"SteamClient_", iface},
        /* nothing to do, nothing to say */
        {"RestartAppIfNecessary", no}, {"RunCallbacks", no}, {"Shutdown", no}, {"RegisterCallback", no}, {"UnregisterCallback", no},
        {"RegisterCallResult", no}, {"UnregisterCallResult", no}, {"ISteamClient_SetWarningMessageHook", no},
        {NULL, NULL}};
    static const struct { const char *n; HleFn f; } cpp[] = {{"SteamUser", i_user}, {"SteamFriends", i_friends}, {"SteamUtils", i_utils},
        {"SteamApps", i_apps}, {"SteamUserStats", i_stats}, {"SteamMatchmaking", i_match}, {"SteamNetworking", i_net}, {NULL, NULL}};
    for (int i = 0; cpp[i].n; i++) if (!strcmp(cpp[i].n, name)) return cpp[i].f;
    int flat = !strncmp(name, "SteamAPI_", 9);
    const char *s = flat ? name + 9 : name;
    for (int i = 0; t[i].n; i++) if (!strcmp(t[i].n, s)) return t[i].f;
    if (!strcmp(s, "ISteamApps_BIsDlcInstalled") || !strcmp(s, "ISteamApps_BIsSubscribedApp")) return flat ? dlc_flat : dlc;
    if (!strncmp(s, "ISteamClient_GetISteam", 22)) return iface;
    fprintf(stderr, "usf: Steam: %s: answered with 0\n", name);
    return no;
}
