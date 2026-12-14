// Wii disc error messages in each system language.
// The strings keep the game's Windows-1252 bytes; non-ASCII characters are octal escapes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_PlatformFileAccessUtils.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// One row per disc error, one column per Wii system language (0 Japanese, 1 English, 2 German, 3 French, 4 Spanish,
// 5 Italian). Japanese has no text.
const char *g_aaszErrorMessages[ASURA_WII_NUM_DISC_ERRORS][6] = {
    {   // ASURA_WII_DISC_ERROR_FATAL
        // Japanese: no text
        "",
        // English
        "An error has occurred. Press the Eject Button,\n"
            "remove the Game Disc, and turn the power off.\n"
            "Please read the Wii Operations Manual for more information.",
        // German
        "Ein Fehler ist aufgetreten. Dr\374cke den Ausgabeknopf,\n"
            "entnimm die Disc und schalte die Wii-Konsole aus.\n"
            "Bitte lies die Wii-Bedienungsanleitung, um weitere Informationen zu erhalten.",
        // French
        "Une erreur est survenue. Appuyez sur le bouton EJECT,\n"
            "retirez le disque et \351teignez la console.\n"
            "Veuillez vous r\351f\351rer au mode d'emploi Wii pour plus de d\351tails.",
        // Spanish
        "Se ha producido un error. Pulsa el Bot\363n EJECT,\n"
            "extrae el disco y apaga la consola.\n"
            "Consulta el manual de instrucciones de la consola Wii para obtener m\341s informaci\363n.",
        // Italian
        "Si \350 verificato un errore. Premi il pulsante EJECT,\n"
            "estrai il disco e spegni la console.\n"
            "Per maggiori informazioni,\n"
            "consulta il manuale di istruzioni della console Wii."
    },
    {   // ASURA_WII_DISC_ERROR_NO_DISC
        // Japanese: no text
        "",
        // English
        "Please insert The Simpsons\231 Game Disc.",
        // German
        "Bitte schiebe die\n"
            "Die Simpsons\231 - Das Spiel-Disc ein.",
        // French
        "Veuillez ins\351rer le disque\n"
            "Les Simpson\231 Le Jeu.",
        // Spanish
        "Inserta el disco de\n"
            "Los Simpson\231 El Videojuego.",
        // Italian
        "Inserisci il disco de\n"
            "I Simpson\231 Il Videogioco."
    },
    {   // ASURA_WII_DISC_ERROR_WRONG_DISC
        // Japanese: no text
        "",
        // English
        "Please insert The Simpsons\231 Game Disc.",
        // German
        "Bitte schiebe die\n"
            "Die Simpsons\231 - Das Spiel-Disc ein.",
        // French
        "Veuillez ins\351rer le disque\n"
            "Les Simpson\231 Le Jeu.",
        // Spanish
        "Inserta el disco de\n"
            "Los Simpson\231 El Videojuego.",
        // Italian
        "Inserisci il disco de\n"
            "I Simpson\231 Il Videogioco."
    },
    {   // ASURA_WII_DISC_ERROR_READ_ERROR
        // Japanese: no text
        "",
        // English
        "The Game Disc could not be read.\n"
            "Please read the Wii Operations Manual\n"
            "for more information.",
        // German
        "Diese Disc kann nicht gelesen werden.\n"
            "Bitte lies die Wii-Bedienungsanleitung,\n"
            "um weitere Informationen zu erhalten.",
        // French
        "Impossible de lire le disque.\n"
            "Veuillez vous r\351f\351rer au mode d'emploi Wii\n"
            "pour plus de d\351tails.",
        // Spanish
        "No se puede leer el disco.\n"
            "Consulta el manual de instrucciones de la\n"
            "consola Wii para obtener m\341s informaci\363n.",
        // Italian
        "Impossibile leggere il disco.\n"
            "Per maggiori informazioni, consulta il\n"
            "manuale di istruzioni della console Wii."
    }
};

// Message for a disc error in the system language. Languages outside English..Italian fall back to English.
// NOTE: string reuse is off from here to the end of the file, so the empty string returned for an unknown error
// is a separate string from the table's.
#pragma dont_reuse_strings on
const char *Asura_PlatformFileAccessUtils::PlatformProject_GetDiscErrorString(ASURA_WII_DISC_ERROR eError)
{
    if ((unsigned int)eError <= ASURA_WII_DISC_ERROR_READ_ERROR) {
        unsigned char ucLanguage = SCGetLanguage();
        bool bSupported = ucLanguage >= 1 && ucLanguage <= 5;
        unsigned char ucIndex = bSupported ? ucLanguage : 1;
        return g_aaszErrorMessages[eError][ucIndex];
    }
    return "";
}
