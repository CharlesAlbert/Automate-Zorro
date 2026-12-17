// AZ_Ordre.cpp : script d'essai de -trade/-stop d'AutomateZorro, étape 2b (docs/Validation-VM.md).
//
// !!! PASSE UN VRAI ORDRE À LA BANQUE !!! Décision explicite du demandeur (17/12/2026).
// Le compte Demo de Zorro ne protège de rien : certains plugins (dont CA-Bourse) l'ignorent.
//
// Ce qu'il fait, une seule fois, en mode Trade et en séance :
//   - UN ordre d'ACHAT À COURS LIMITÉ de QUANTITE actions, limite ~ECART_PCT % SOUS le cours, en GTC :
//     il reste en attente (non exécuté) et le trade reste « en attente » côté Zorro jusqu'au Stop ;
//   - il ne ferme rien, n'annule rien, ne passe aucun autre ordre.
// But : observer le ou les dialogues de Zorro au Stop avec un vrai trade en attente.
// Fin d'essai : au Stop, répondre Oui à une éventuelle question de fermeture (le pilote CA-Bourse
// annule alors l'ordre à la banque), puis VÉRIFIER SUR LE SITE que l'ordre est « Annulé ».
//
// Verrous :
//   1. ESSAI_AUTORISE vaut 0 dans le dépôt : le script ne fait rien. Le passer à 1 localement pour
//      compiler l'essai, ne jamais commiter cette modification ;
//   2. ordre toujours limité, montant QUANTITE x limite entre MONTANT_MIN et MONTANT_MAX, séance
//      vérifiée (heure de Paris), un seul envoi (drapeau posé AVANT enterLong), jamais fantôme ;
//   3. côté plugin : AllowOrderPlacement=1 pendant l'essai SEULEMENT ;
//   4. côté AutomateZorro : section [Trade] Trade=Real pour ce script seul, retirée après l'essai.
// N'utilise que des fonctions de Zorro. Zorro64 n'exécute pas de lite-C : compiler en DLL (Strategy).
#include <zorro.h>

#define ESSAI_AUTORISE 0         // 0 = AUCUN ORDRE (valeur du dépôt). 1 = essai réel, localement.
#define ACTIF "FR0013227113"     // SOITEC (SOI), Euronext Paris, par son ISIN
#define QUANTITE 10              // actions
#define ECART_PCT 20.0           // limite à 20 % sous le cours
#define MONTANT_MIN 500.0        // euros (fourchette du pilote CA-Bourse)
#define MONTANT_MAX 1000.0

static int g_envoye = 0;         // 1 dès que l'ordre a été tenté : plus jamais d'autre tentative

static int seance()              // Euronext Paris, avec une marge : 9:05-17:25 heure de Paris, lundi-vendredi
{
	int t = (int)ltod(CET, 0);
	return dow(0) >= 1 && dow(0) <= 5 && t >= 905 && t <= 1725;
}

DLLFUNC void run()
{
	if (is(INITRUN)) g_envoye = 0;
	BarPeriod = 1;
	LookBack = 0;

	if (!is(TRADEMODE)) { quit("AZ_Ordre : a lancer en mode Trade seulement."); return; }
	if (!ESSAI_AUTORISE) { quit("AZ_Ordre : ESSAI_AUTORISE a 0, aucun ordre (verrou du script)."); return; }
	asset(ACTIF);
	TradeMode &= ~TR_PHANTOM;    // un vrai trade : c'est le but de l'essai
	if (is(INITRUN)) return;
	if (g_envoye) return;

	// Trade repris d'une session précédente : on le garde tel quel, sans nouvel ordre.
	int repris = 0;
	for (open_trades) ++repris;
	if (repris > 0) {
		g_envoye = 1;
		printf("\n[AZ_Ordre] %d trade(s) repris de la session precedente : AUCUN nouvel ordre.", repris);
		return;
	}
	if (!seance()) { g_envoye = 1; quit("AZ_Ordre : hors seance (9:05-17:25 Paris, lundi-vendredi), aucun ordre."); return; }

	const var cours = priceClose(0);
	if (!(cours > 0)) return;    // pas encore de cours : barre suivante
	const var limite = floor(cours * (1. - ECART_PCT / 100.) * 100.) / 100.;   // arrondie vers le BAS
	const var parts = QUANTITE * LotAmount;
	const var montant = parts * limite;
	if (LotAmount != 1 || montant < MONTANT_MIN || montant > MONTANT_MAX || !(limite > 0) || limite >= cours) {
		g_envoye = 1;
		printf("\n[AZ_Ordre] verifications refusees : cours %.2f, limite %.2f, LotAmount %.0f, montant %.2f",
		       (double)cours, (double)limite, (double)LotAmount, (double)montant);
		quit("AZ_Ordre : verifications refusees, aucun ordre.");
		return;
	}

	g_envoye = 1;                // posé AVANT l'envoi : une seule tentative, quoi qu'il arrive
	TradeMode |= TR_GTC;
	Lots = QUANTITE;
	OrderLimit = limite;
	printf("\n[AZ_Ordre] ACHAT LIMITE %d x %s a %.2f (cours %.2f, montant %.2f EUR), GTC",
	       QUANTITE, ACTIF, (double)limite, (double)cours, (double)montant);
	TRADE* t = enterLong();
	OrderLimit = 0;
	if (!t) {
		quit("AZ_Ordre : ordre refuse ou non transmis (voir les messages du plugin). Aucun autre essai.");
		return;
	}
	ThisTrade = t;
	if (TradeIsPhantom) {
		printf("\n[AZ_Ordre] !!! trade FANTOME : l'essai n'est pas probant (TR_PHANTOM actif ?).");
		return;
	}
	if (TradeIsPending)
		printf("\n[AZ_Ordre] ordre en attente (non execute) : verifier sur le site, puis Stop et noter les dialogues.");
	else
		printf("\n[AZ_Ordre] !!! ORDRE EXECUTE : position REELLE de %d %s. Ne plus rien lancer ; decider de la suite.", QUANTITE, ACTIF);
}
