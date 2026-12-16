// AZ_Period.cpp : script de contrôle de -period d'AutomateZorro, sans historique ni ordre.
// Zorro64 n'exécute pas de lite-C (.c) : ce source C++ se compile en DLL comme vos autres
// scripts (dossier Strategy). Ne fixe pas BarPeriod : la valeur affichée est celle que Zorro
// a prise du réglage Period de la fenêtre au démarrage du Test.
#include <zorro.h>

DLLFUNC void main()
{
	printf("\nAZ_Period : BarPeriod %.0f", (var)BarPeriod);
}
