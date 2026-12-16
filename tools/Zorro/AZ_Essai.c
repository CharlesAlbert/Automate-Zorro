// AZ_Essai.c : script d'essai d'AutomateZorro (-test), sans historique ni ordre.
// À copier dans le dossier Strategy de Zorro. Écrit trois lignes, attend 10 s, puis s'arrête.
// Sert à vérifier : démarrage, bouton occupé, lignes journalisées, fin détectée, délai dépassé
// (avec -test 5).

function main()
{
	printf("\nAZ_Essai : debut");
	printf("\nAZ_Essai : attente de 10 s");
	wait(10000);
	printf("\nAZ_Essai : fin");
}
