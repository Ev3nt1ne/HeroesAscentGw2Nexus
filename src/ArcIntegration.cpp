// ArcIntegration.cpp
#include "ArcIntegration.h"
#include "Globals.h"
#include <string>
#include <thread>
#include <unordered_set>
#include "Network.h"
#include "Logger.h"
#include <Windows.h>


extern AddonAPI* APIDefs;

// Valori di cbtstatechange di ArcDPS che ci interessano.
// Fonte: deltaconnected.com/arcdps/evtc/README.txt (verificato 2026-07-14).
// ArcDPS MODERNO consegna l'applicazione/rimozione dei buff come STATECHANGE
// (non più come "buff==1 && is_statechange==0", firma ormai obsoleta che non
// scattava più — vedi docs/buff-probe-findings.md). Ri-verificare a ogni
// aggiornamento di ArcDPS: Delta aggiunge i nuovi statechange IN CODA, quindi
// questi valori sono stabili ma non garantiti.
static constexpr uint8_t CBTS_BUFFINITIAL       = 18; // buff già attivo all'inizio del tracking (login/cambio mappa)
static constexpr uint8_t CBTS_BUFFAPPLY         = 69; // buff applicato
static constexpr uint8_t CBTS_BUFFREMOVE_SINGLE = 71; // rimosso uno stack
static constexpr uint8_t CBTS_BUFFREMOVE_ALL    = 72; // rimossi tutti gli stack

void RawDump(void* data, const char* area)
{
    if (!data) return;

    unsigned char* bytes = reinterpret_cast<unsigned char*>(data);
    const size_t dumpSize = 256; // aumenta se vuoi

    char buffer[4096];
    char* out = buffer;

    // Prima riga
    out += sprintf_s(out, buffer + sizeof(buffer) - out,
        "[RAW DUMP] area=%s ptr=%p\n",
        area, data);

    // Hex dump
    for (size_t i = 0; i < dumpSize; ++i) {

        if (i % 16 == 0) {
            out += sprintf_s(out, buffer + sizeof(buffer) - out,
                "\n%04zu: ", i);
        }

        out += sprintf_s(out, buffer + sizeof(buffer) - out,
            "%02X ", bytes[i]);
    }

    // Log finale
    APIDefs->Log(ELogLevel_DEBUG, "ArcDump", buffer);
}

void OnBuffApplied(uint32_t buffId, const char* buffName) {
    //char msg[256];
    //sprintf_s(msg, "[BUFF DETECTED] buffId=%u | name=%s",
    //    buffId,
    //    (buffName ? buffName : "(unknown)")
    //);
    //APIDefs->Log(ELogLevel_DEBUG, "ArcIntegration", msg);

    SendPlayerUpdate(PlayerEventType::BUFF_APPLIED, buffId, buffName);
}

/* === Callback per gli eventi di combattimento === */
void OnArcCombat(void* data, const char* sourceArea) {
    if (!data) return;
    EvCombatData* e = static_cast<EvCombatData*>(data);
    if (!e || !e->ev) return;

    // Uso del tomo di livello
    static constexpr uint32_t kTomeSkillId = 1080;

    // anti-duplicati
    static uint64_t gLastTomeSentMs = 0;

    const bool srcSelf = (e->src && e->src->self == 1);
    const uint8_t sc = e->ev->is_statechange;
    const uint8_t act = e->ev->is_activation;
    const uint32_t sid = e->ev->skillid;
    const uint64_t nowMs = GetTickCount64();

    // timestamp per monitorare il flusso di eventi (SOLO se probeOn)
    const bool probeOn = ProbeIsEnabled();

    // timestamp per monitorare il flusso di eventi (solo se probeOn)
    static uint64_t lastPrint = 0;
    static uint32_t evCount = 0;
    static bool prevProbeOn = false;

    if (probeOn) {
        if (!prevProbeOn) {       // appena riattivato
            lastPrint = nowMs;
            evCount = 0;
        }

        evCount++;

        if (nowMs - lastPrint > 2000) {
            lastPrint = nowMs;
            char msg[128];
            sprintf_s(msg, sizeof(msg), "[ARCDPS] events in last 2s: %u", evCount);
            APIDefs->Log(ELogLevel_INFO, "ArcIntegration", msg);
            evCount = 0;
        }

        ProbePush(e, sourceArea);
        ProbeAutoDumpIfInteresting(e, sourceArea);
    }

    prevProbeOn = probeOn;

    // === Log SOLO quando il soggetto al 50% è il TUO personaggio ===
    if (e->ev->is_fifty == 1 && e->dst && e->dst->self == 1) {

        PlayerBelow50HP = true;
        PlayerBelow50HP_Time = GetTickCount64();

        //const char* skill = (e->skillname ? e->skillname : "(no skill)");

        //char msg[256];
        //sprintf_s(msg,
        //    "[HP50] PLAYER dropped below 50%% HP! Incoming skill=%s (id=%u)",
        //    skill,
        //    e->ev->skillid
        //);

        //APIDefs->Log(ELogLevel_INFO, "ArcIntegration", msg);
    }


    // === LOG RAW LEGGIBILE ===
    /*LogArcEvent(e, sourceArea);*/
    /*LogArcEventUltraCompact(e, sourceArea);*/

    const char* src = (e->src && e->src->name && strlen(e->src->name)) ? e->src->name : "(unknown)";
    const char* dst = (e->dst && e->dst->name && strlen(e->dst->name)) ? e->dst->name : "(unknown)";
    const char* skill = (e->skillname && strlen(e->skillname)) ? e->skillname : "(no skill)";

    // Esempio semplice: logga solo gli eventi di danno positivi
    //if (e->ev->value > 0 && e->src && e->src->self == 1) {
    //    char msg[512];
    //    sprintf_s(msg,
    //        "[%s] %s hit %s for %d dmg (Skill: %s - ID: %u)",
    //        sourceArea,
    //        src,
    //        dst,
    //        e->ev->value,
    //        skill,
    //        e->ev->skillid
    //    );

    //    APIDefs->Log(ELogLevel_INFO, "ArcIntegration", msg);
    //}


    // ============================================================
    // TOME DETECTION (skillid 1080)
    // ============================================================

    //if (srcSelf &&
    //    sc == 0 &&
    //    act == 1 /*START*/ &&
    //    sid == kTomeSkillId)
    //{
    //    if (nowMs - gLastTomeSentMs > 1500) {
    //        SendPlayerUpdate(PlayerEventType::TOME_USED, kTomeSkillId, "Tome");
    //        gLastTomeSentMs = nowMs;
    //    }
    //}

    // === Rilevazione Skill 6 (cura attiva) ===
    if (e->src && e->src->self == 1) {

        // Deve essere un evento di attivazione
        if (e->ev->is_activation != 0) {

            uint32_t skillId = e->ev->skillid;

            // Debug
            //char logMsg[512];
            //sprintf_s(logMsg,
            //    "[HEAL ACTIVATION CHECK] skillid: %u, skillname: %s",
            //    skillId,
            //    (e->skillname ? e->skillname : "(unknown)"));
            //APIDefs->Log(ELogLevel_DEBUG, "ArcIntegration", logMsg);

            // Skill 6 ID list
            static std::unordered_set<uint32_t> HealSkillIDs = {
                9102,   // Guardian Shelter
                21664,  // Guardian Litany of Wrath
                9083,   // Guardian Receive the Light!
                9158,   // Guardian Signet of Resolve

                26937,  // Revenant Enchanted Daggers
				29148,  // Revenant Ventari - Project Tranquility
                28427,  // Revenant Ventari's Will
                28219,  // Revenant Empowering Misery
                28219,  // Revenant Soothing Stone

				14401,  // Warrior Mending
                14402,  // Warrior To the Limit!
                14389,  // Warrior Healing Signet
                21815,  // Warrior Defiant Stance

                5834,   // Engineer Elixir H
                5802,   // Engineer Med Kit
                21659,  // Engineer A.E.D.
                30881,  // Engineer A.E.D.
                5980,   // Engineer Cleansing Burst
                5857,   // Engineer Healing Turret
                5857,   // Engineer Detonate Healing Turret

                12377,  // toolbelt - Blessing of Dwayna 
                29772,  // toolbelt - bandage from Med Kit
				6176,   // toolbelt - Regenerating Mist from Healing Turret

                31914,  // Ranger We Heal As One!
				21773,  // Ranger Water Spirit
                21776,  // Ranger - Water Spirit - Aqua Surge
                12483,  // Ranger Troll Unguent
                12489,  // Ranger Healing Spring

                13027,  // Thief Hide in Shadows
                13050,  // Thief Signet of Malice
                13021,  // Thief Withdraw
                21778,  // Thief Skelk Venom

                21656,  // Elementalist Arcane Brilliance
                5507,   // Elementalist Ether Renewal
                5503,   // Elementalist Signet of Restoration
				5569,   // Elementalist Glyph of Elemental Harmony
                34743,  // Glyph of Elemental Harmony(fire)
                34651,  // Glyph of Elemental Harmony(water)
                34724,  // Glyph of Elemental Harmony(air)
                34609,  // Glyph of Elemental Harmony(earth)

                10176,  // Mesmer Ether Feast
                10177,  // Mesmer Mirror
                10213,  // Mesmer Mantra of Recovery
                10214,  // Mesmer Power Return
                21750,  // Mesmer Signet of the Ether

                10548,  // Necromancer Consume Conditions
				10547,  // Necromancer Summon Blood Fiend
                10577,  // Necromancer Taste of Death
                21762,  // Necromancer Signet of Vampirism
                60625,  // Necromancer Signet of Vampirism
				10527,  // Necromancer Well of Blood
                10670,  // Necromancer Well of Blood

                12360,  // Human Prayer to Dwayna
                12440,  // Sylvari Healing Seed
            };

            if (HealSkillIDs.count(skillId)) {

                //APIDefs->Log(ELogLevel_WARNING, "ArcIntegration",
                //    "[VIOLATION] Player used healing skill 6!");

                SendPlayerUpdate(PlayerEventType::HEALING_USED);
            }
        }
    }


    // === Rilevazione BUFF vietati applicati al GIOCATORE ===
    // Cogliamo sia il buff appena applicato (CBTS_BUFFAPPLY) sia uno GIÀ ATTIVO
    // al login/cambio mappa (CBTS_BUFFINITIAL) — così un boost di gilda o un cibo
    // acceso PRIMA di avviare non sfugge. Richiediamo dst->self: conta solo il
    // buff SUL giocatore (in un tentativo reale è comunque in solo, ma questo
    // evita falsi positivi dai buff altrui durante i test in squad).
    // NB: non filtriamo su e->ev->buff — negli eventi CBTS_BUFFINITIAL quel campo
    // NON vale 1 (osservato = 18); lo statechange stesso identifica l'evento buff.
    const bool isSelfBuffEvent =
        (sc == CBTS_BUFFAPPLY || sc == CBTS_BUFFINITIAL) &&
        e->dst && e->dst->self == 1;

    if (isSelfBuffEvent)
    {
        const char* buffName = e->skillname ? e->skillname : "";
        uint32_t buffId = e->ev->skillid;

        // Buff vietati per ID (stabile, indipendente dalla lingua del client).
        // Il server traduce ID/nome nel codice di violazione corretto
        // (BUFF_FORBIDDEN_*): qui SOLO rilevare e inoltrare, mai giudicare.
        //
        // AFFIDABILITÀ (verificato in-game 2026-07-14 → docs/buff-probe-findings.md):
        //  - Cibo/Enhancement: AFFIDABILE — ArcDPS emette apply e replay BUFFINITIAL.
        //  - Boost di gilda + Reinforced Armor: BEST-EFFORT. ArcDPS NON emette in modo
        //    affidabile l'apply di questi buff (un boost già attivo o cambiato spesso
        //    non genera alcun evento catturabile; Reinforced Armor mai osservato). Quando
        //    scatta è corretto (nessun falso positivo), ma NON è una copertura completa:
        //    l'enforcement primario del vantaggio di gilda resta lato server (controllo
        //    rappresentazione, ban gilda-hall) + review livestream. Vedi docs/TODO.md.
        static const std::unordered_set<uint32_t> ForbiddenBuffIDs = {
            9994,   // Nourishment (categoria cibo)    — regola 9 (affidabile)
            9958,   // Enhancement (categoria utility) — regola 9 (affidabile)
            9283,   // Reinforced Armor  — regola 8 (best-effort: ID mai osservato live, da confermare)
            // --- Boost di gilda (regola 7) ---
            33106,  // Guild Experience Boost
            32103,  // Guild Karma Boost
            32665,  // Guild WvW Experience Bonus
            33362,  // Guild PvP Reward Track Boost
            33772,  // Guild Map Bonus Boost
            33833,  // Guild Item Research
            33969,  // Guild Crafting Boost
            33984,  // Guild Gathering Boost
            35126,  // Guild WvW Reward Track Boost
        };

        // Fallback per NOME sulle categorie generiche cibo/utility: cibi diversi
        // possono applicare un ID specifico diverso da 9994/9958 pur mantenendo il
        // nome di categoria "Nourishment"/"Enhancement" (che il server riconosce).
        const bool byName = (strcmp(buffName, "Nourishment") == 0 ||
                             strcmp(buffName, "Enhancement") == 0);

        if (ForbiddenBuffIDs.count(buffId) || byName)
        {
            OnBuffApplied(buffId, buffName);
        }
    }

}

/* === Inizializzazione ArcDPS Integration === */
void InitArcIntegration(AddonAPI* api) {
    if (!api) return;
    APIDefs = api;

    api->Log(ELogLevel_INFO, "ArcIntegration", "Initializing ArcDPS combat event hooks...");

    // Prova a collegarsi direttamente agli eventi se ArcDPS è caricato
    try {
        api->Events.Subscribe("EV_ARCDPS_COMBATEVENT_LOCAL_RAW", [](void* data) {
            OnArcCombat(data, "LOCAL");
            });

        api->Events.Subscribe("EV_ARCDPS_COMBATEVENT_SQUAD_RAW", [](void* data) {
            OnArcCombat(data, "SQUAD");
            });

        api->Log(ELogLevel_INFO, "ArcIntegration", "ArcDPS event subscriptions complete.");
    }
    catch (...) {
        api->Log(ELogLevel_WARNING, "ArcIntegration", "ArcDPS event system not available (is ArcDPS loaded?).");
    }
}
