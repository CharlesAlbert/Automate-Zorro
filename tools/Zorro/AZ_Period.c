// AZ_Period.c : script de contrôle de -period d'AutomateZorro, sans historique ni ordre.
// À copier dans le dossier Strategy de Zorro. Ne fixe pas BarPeriod : la valeur affichée est
// celle que Zorro a prise du réglage Period de la fenêtre au démarrage du Test.

function main()
{
	printf("\nAZ_Period : BarPeriod %.0f", (var)BarPeriod);
}
