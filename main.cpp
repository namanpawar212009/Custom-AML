#include <mod/amlmod.h>
#include <mod/logger.h>
#include <jni.h>
#include <string>
#include <cmath>
#include <algorithm>

// =============================================================
// 1. YOUR MOD INFO <--- PUT YOURS HERE
// =============================================================
MYMOD(net.yourname.npctalkai, NPCTalkAI, 1.0, YourName)

void* hGTASA = nullptr;
uintptr_t pGTASA = 0;

// Track the closest NPC and state
void* g_NearestPed = nullptr;
bool g_IsTyping = false;

// =============================================================
// 2. GTA SA ENGINE FUNCTIONS (v2.00 32-bit Example Offsets)
//    <--- PUT YOURS HERE: Replace offsets if you use v2.10 64-bit
// =============================================================
void* (*FindPlayerPed)(int playerId);
void  (*AddMessageJumpQ)(const char* text, unsigned int time, unsigned short flag, bool bPreviousBrief);
void  (*SetWantedLevel)(void* playerWanted, int level);

// Helper: Calculate 3D distance between CJ and an NPC
float GetDistance(float x1, float y1, float z1, float x2, float y2, float z2)
{
    return std::sqrt((x2 - x1)*(x2 - x1) + (y2 - y1)*(y2 - y1) + (z2 - z1)*(z2 - z1));
}

// =============================================================
// 3. NPC REACTION ENGINE (Talk, Fear, Run, Call Police)
// =============================================================
void TriggerNPCReaction(void* ped, const std::string& rawReply)
{
    if (!ped) return;

    std::string replyText = rawReply;
    std::string action = "TALK";

    // Check which reaction tag the AI (or keyword brain) chose
    if (rawReply.find("[POLICE]") != std::string::npos) {
        action = "POLICE";
        replyText = rawReply.substr(8); // Remove "[POLICE]" tag
    }
    else if (rawReply.find("[RUN]") != std::string::npos) {
        action = "RUN";
        replyText = rawReply.substr(5); // Remove "[RUN]" tag
    }
    else if (rawReply.find("[FEAR]") != std::string::npos) {
        action = "FEAR";
        replyText = rawReply.substr(6); // Remove "[FEAR]" tag
    }
    else if (rawReply.find("[TALK]") != std::string::npos) {
        action = "TALK";
        replyText = rawReply.substr(6); // Remove "[TALK]" tag
    }

    // Show the NPC's spoken line on screen as a GTA subtitle
    if (AddMessageJumpQ) {
        AddMessageJumpQ(replyText.c_str(), 4000, 0, false);
    }

    // Execute the physical reaction in GTA SA
    if (action == "POLICE")
    {
        logger->Info("NPC Reaction: CALLING POLICE!");
        // <--- PUT YOURS HERE: Call GTA SA's TaskComplexUseMobilePhone(ped)
        // Give CJ a 1-Star Wanted Level so cops arrive:
        // void* playerPed = FindPlayerPed(0);
        // SetWantedLevel(playerWantedPtr, 1);
    }
    else if (action == "RUN")
    {
        logger->Info("NPC Reaction: RUNNING AWAY!");
        // <--- PUT YOURS HERE: Call GTA SA's TaskComplexSmartFleeEntity(ped, FindPlayerPed(0))
    }
    else if (action == "FEAR")
    {
        logger->Info("NPC Reaction: COWERING IN FEAR!");
        // <--- PUT YOURS HERE: Play "handsup" or "duck" animation on ped
    }
    else
    {
        logger->Info("NPC Reaction: NORMAL TALK!");
        // <--- PUT YOURS HERE: Play "IDLE_chat" talking animation on ped
    }
}

// =============================================================
// 4. AI / KEYWORD BRAIN (Processes what you typed)
// =============================================================
void ProcessPlayerMessage(const std::string& playerMsg)
{
    // Lowercase copy for easy offline keyword testing
    std::string msg = playerMsg;
    std::transform(msg.begin(), msg.end(), msg.begin(), ::tolower);

    // STAGE 1 OFFLINE TEST (Works without internet!)
    // <--- PUT YOURS HERE: Later, replace this block with your Groq/Gemini HTTPS API call!
    std::string aiResponse = "[TALK] Hey CJ, nice day in Los Santos!";

    if (msg.find("rob") != std::string::npos || msg.find("crime") != std::string::npos || msg.find("steal") != std::string::npos) {
        aiResponse = "[POLICE] That's illegal! I'm calling emergency services right now!";
    }
    else if (msg.find("bomb") != std::string::npos || msg.find("kill") != std::string::npos || msg.find("shoot") != std::string::npos) {
        aiResponse = "[RUN] Ahhh! Help! Stay away from me!";
    }
    else if (msg.find("money") != std::string::npos || msg.find("gun") != std::string::npos || msg.find("scared") != std::string::npos) {
        aiResponse = "[FEAR] Please don't hurt me! Take whatever you want!";
    }

    // Trigger the chosen reaction on the nearest NPC
    TriggerNPCReaction(g_NearestPed, aiResponse);
    g_IsTyping = false;
}

// =============================================================
// 5. ANDROID KEYBOARD DIALOG (Opens text box on your OPPO F3)
// =============================================================
void OpenAndroidTypingBox()
{
    if (g_IsTyping || !g_NearestPed) return;
    g_IsTyping = true;

    JNIEnv* env = aml->GetJNIEnvironment();
    if (!env) {
        g_IsTyping = false;
        return;
    }

    // <--- PUT YOURS HERE: JNI call to show Android AlertDialog + EditText
    // When user presses "Send" on the Android keyboard, pass the typed text into:
    // ProcessPlayerMessage(typedTextFromKeyboard);
}

// =============================================================
// 6. MAIN GAME LOOP HOOK (Runs every frame while playing)
// =============================================================
DECL_HOOKv(GameProcess)
{
    GameProcess(); // Run original GTA SA frame logic first

    if (!FindPlayerPed) return;
    void* cj = FindPlayerPed(0);
    if (!cj) return;

    // <--- PUT YOURS HERE: Loop through CPools::ms_pPedPool to find closest NPC within 3.0 meters
    // void* closest = FindClosestPedToCJ(cj, 3.0f);
    // g_NearestPed = closest;

    // If g_NearestPed != nullptr:
    // 1. Show on-screen "TALK" touch button
    // 2. If player taps "TALK" button -> call OpenAndroidTypingBox();
}

// =============================================================
// 7. MOD ENTRY POINT (Runs once when GTA SA starts)
// =============================================================
extern "C" void OnModLoad()
{
    logger->SetTag("NPCTalkAI");
    hGTASA = aml->GetLibHandle("libGTASA.so");
    pGTASA = aml->GetLib("libGTASA.so");

    if (!hGTASA || !pGTASA) {
        logger->Error("libGTASA.so not found!");
        return;
    }

    // <--- PUT YOURS HERE: Bind GTA SA function symbols/offsets
    SET_TO(FindPlayerPed,   aml->GetSym(hGTASA, "_Z13FindPlayerPedi"));
    SET_TO(AddMessageJumpQ, aml->GetSym(hGTASA, "_ZN9CMessages15AddMessageJumpQEPKcjtbb"));

    // Hook CGame::Process so our NPC detector runs every frame
    HOOK(GameProcess, aml->GetSym(hGTASA, "_ZN5CGame7ProcessEv"));

    logger->Info("NPCTalkAI Base Structure Loaded!");
}
