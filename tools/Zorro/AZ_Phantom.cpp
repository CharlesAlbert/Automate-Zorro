// AZ_Phantom.cpp : script d'essai de -trade/-stop d'AutomateZorro, étape 2a (docs/Validation-VM.md).
// Il ouvre UN trade FANTÔME (TR_PHANTOM) et le garde ouvert jusqu'au Stop, pour observer le ou les
// dialogues que Zorro affiche au Stop quand un trade est ouvert.
//
// Aucun ordre n'est envoyé au broker. Le manuel de Zorro (trademode.htm) : « The trades are simulated
// and not sent to the broker API ». N'utilise que des fonctions de Zorro : indépendant du broker.
// Second verrou, côté broker : laisser le plugin refuser tout ordre (pour CA-Bourse,
// AllowOrderPlacement=0 dans CA-Zorro.ini). Attention : le type de compte Demo de Zorro ne protège
// de rien, certains plugins l'ignorent et se connectent au compte réel.
//
// Zorro64 n'exécute pas de lite-C (.c) : ce source C++ se compile en DLL comme vos autres scripts
// (dossier Strategy). Hors mode Trade, le script s'arrête sans rien faire.
#include <zorro.h>

#define ACTIF "FR0013227113"   // nom de l'actif dans la liste d'actifs (ici SOITEC par son ISIN)

static int g_ouvert = 0;       // 1 quand le trade fantôme est ouvert
static int g_essais = 0;       // tentatives d'ouverture refusées par Zorro

DLLFUNC void run()
{
	if (is(INITRUN)) {
		g_ouvert = 0;
		g_essais = 0;
		// Barres aussi la nuit et le week-end, comme les scripts d'essai du pilote : l'essai se
		// fait marché fermé.
		BarMode = (BarMode & ~(BR_WEEKEND | BR_MARKET)) | BR_FLAT;
		StartWeek = 10000;
		EndWeek = 72359;
	}
	BarPeriod = 1;
	LookBack = 0;

	if (!is(TRADEMODE)) {
		quit("AZ_Phantom : a lancer en mode Trade seulement (aucun trade en Test).");
		return;
	}
	asset(ACTIF);

	// Verrou du script : chaque trade de ce script est fantôme. Mis à chaque barre, avant tout
	// enterLong, et vérifié.
	TradeMode |= TR_PHANTOM;
	if (!(TradeMode & TR_PHANTOM)) {
		quit("AZ_Phantom : TR_PHANTOM non pris en compte, aucun trade (verrou du script).");
		return;
	}
	if (is(INITRUN))
		return;

	if (!g_ouvert) {
		// Trade repris d'une session précédente (Zorro recharge les trades ouverts au démarrage,
		// par exemple après « Non » à la question de fermeture). Le script ne garde qu'un trade
		// FANTÔME : un trade réel rechargé arrête l'essai, sans y toucher (le fermer enverrait un
		// ordre). Tout trade ouvert compte, long ou court.
		int repris = 0;
		for (open_trades)
			if (TradeIsOpen) {
				if (!TradeIsPhantom) {
					printf("\n[AZ_Phantom] !!! TRADE REEL OUVERT (non fantome) : ESSAI ARRETE, trade NON touche. Prevenir.");
					quit("AZ_Phantom : trade reel ouvert detecte, essai arrete sans y toucher.");
					return;
				}
				++repris;
			}
		if (repris > 0) {
			g_ouvert = 1;
			printf("\n[AZ_Phantom] %d trade(s) fantome(s) repris de la session precedente : aucun nouveau trade.", repris);
			return;
		}
		Lots = 1;
		TRADE* t = enterLong();
		if (!t) {
			if (++g_essais == 1 || g_essais % 10 == 0)
				printf("\n[AZ_Phantom] ouverture refusee par Zorro (%d essai(s)) : actif Closed ?", g_essais);
			return;
		}
		ThisTrade = t;
		if (!TradeIsPhantom) {   // ne devrait jamais arriver : ne pas sortir, une sortie enverrait un ordre
			printf("\n[AZ_Phantom] !!! LE TRADE OUVERT N'EST PAS FANTOME : ESSAI ARRETE, trade NON touche. Prevenir.");
			quit("AZ_Phantom : trade non fantome, essai arrete sans y toucher.");
			return;
		}
		g_ouvert = 1;
		// Marché fermé, le prix d'entrée peut être nul ou ancien : sans importance pour un fantôme.
		printf("\n[AZ_Phantom] trade fantome ouvert : %s, 1 lot, prix %.2f (sans signification marche ferme)",
		       ACTIF, (double)t->fEntryPrice);
		printf("\n[AZ_Phantom] garde ouvert jusqu'au Stop : noter les dialogues de Zorro au Stop.");
	}
}
