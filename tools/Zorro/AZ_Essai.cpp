// AZ_Essai.cpp : script d'essai d'AutomateZorro (-test), sans historique ni ordre.
// Zorro64 n'exécute pas de lite-C (.c) : ce source C++ se compile en DLL comme vos autres
// scripts (dossier Strategy). Écrit trois lignes, attend 10 s, puis s'arrête.
// Sert à vérifier : démarrage, bouton occupé, lignes journalisées, fin détectée, délai dépassé
// (avec -test 5).
#include <zorro.h>

DLLFUNC void main()
{
	printf("\nAZ_Essai : debut");
	printf("\nAZ_Essai : attente de 10 s");
	wait(10000);
	printf("\nAZ_Essai : fin");
}
