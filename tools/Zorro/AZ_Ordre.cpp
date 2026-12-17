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
// Selon le développeur du pilote (17/12/2026) : l'ordre part sur le compte principal, au comptant,
// avec une validité « jour » à la banque (GFD) même en GTC Zorro : non annulé, il tombe le soir.
//
// Verrous :
//   1. ESSAI_AUTORISE vaut 0 dans le dépôt : le script ne fait rien. Le passer à 1 localement pour
//      compiler l'essai, ne jamais commiter cette modification ;
//   2. ordre toujours limité, montant QUANTITE x limite entre MONTANT_MIN et MONTANT_MAX, séance
//      vérifiée (heure de Paris ; jours fériés NON connus : vérifier que la bourse est ouverte),
//      jamais fantôme ;
//   3. UN SEUL ORDRE, même si Zorro est relancé : le témoin TEMOIN est écrit AVANT enterLong ; s'il
//      existe au démarrage, le script quitte sans rien faire. Le supprimer à la main pour refaire
//      un essai ;
//   4. côté plugin : AllowOrderPlacement=1 pendant l'essai SEULEMENT.
// L'essai se fait à la souris : AutomateZorro n'intervient pas (aucune section [Trade] nécessaire).
// Compte des ordres : CTO_CA (choix du demandeur, 17/12/2026), règlement au comptant (CPT), par deux
// commandes du pilote CA-Bourse (code fourni par son développeur), à l'INITRUN puis de nouveau juste
// avant l'envoi (une reconnexion remet le compte principal). Ce sont les seules dépendances au
// broker ; elles sont refusées par tout autre plugin (le script quitte alors sans ordre).
// Zorro64 n'exécute pas de lite-C : compiler en DLL (Strategy).
#include <zorro.h>

#define ESSAI_AUTORISE 0         // 0 = AUCUN ORDRE (valeur du dépôt). 1 = essai réel, localement.
#define ACTIF "FR0013227113"     // SOITEC (SOI), Euronext Paris, par son ISIN
#define QUANTITE 10              // actions
#define ECART_PCT 20.0           // limite à 20 % sous le cours
#define MONTANT_MIN 520.0        // euros : pilote CA-Bourse 500-1000, avec une marge (le pilote cale la
                                 // limite au pas inférieur, ce qui baisse le montant)
#define MONTANT_MAX 1000.0
#define TEMOIN "Data\\AZ_Ordre.envoye"   // témoin persistant : un seul ordre, toutes sessions confondues
// Commandes du pilote CA-Bourse (CA-Zorro, include/CA_BrokerCommands.h), valeurs stables données par son
// développeur. Chacune renvoie 1 si le choix est accepté, 0 sinon.
#define CA_BOURSE_COMPTES   4030   // = CA_Bourse_Comptes : compte des ordres suivants
#define CA_BOURSE_REGLEMENT 4032   // = CA_Bourse_Reglement : "CPT" / "SRD" / "" (règle du compte)
#define COMPTE "CTO_CA"            // NOM de compte de CA-Zorro.ini (pas un identifiant bancaire)

static int g_envoye = 0;         // 1 dès que l'ordre a été tenté : plus jamais d'autre tentative
static int g_compteOk = 0;       // 1 quand le pilote a accepté le compte COMPTE et le règlement CPT

static int seance()              // Euronext Paris, avec une marge : 9:05-17:25 heure de Paris, lundi-vendredi
{
	int t = (int)ltod(CET, 0);
	return dow(0) >= 1 && dow(0) <= 5 && t >= 905 && t <= 1725;
}

DLLFUNC void run()
{
	// Pas de remise à zéro en EXITRUN : le pilote remet le compte à zéro à chaque connexion, et rien
	// ne doit toucher au compte pendant la fermeture des trades au Stop.
	if (is(EXITRUN)) return;
	if (is(INITRUN)) { g_envoye = 0; g_compteOk = 0; }
	BarPeriod = 1;
	LookBack = 0;

	if (!is(TRADEMODE)) { quit("AZ_Ordre : a lancer en mode Trade seulement."); return; }
	if (!ESSAI_AUTORISE) { quit("AZ_Ordre : ESSAI_AUTORISE a 0, aucun ordre (verrou du script)."); return; }
	if (is(INITRUN)) {
		if (file_date(TEMOIN) > 0) {
			g_envoye = 1;
			quit("AZ_Ordre : un ordre a deja ete envoye (temoin Data\\AZ_Ordre.envoye). Aucun nouvel ordre.");
			return;
		}
		// Compte puis règlement, AVANT asset() : la marge rendue à Zorro en dépend (pilote CA-Bourse).
		g_compteOk = brokerCommand(CA_BOURSE_COMPTES, (void*)COMPTE) > 0
		          && brokerCommand(CA_BOURSE_REGLEMENT, (void*)"CPT") > 0;
		if (!g_compteOk) {
			g_envoye = 1;
			quit("AZ_Ordre : compte " COMPTE " ou reglement CPT refuse par le pilote, aucun ordre.");
			return;
		}
		printf("\n[AZ_Ordre] compte des ordres " COMPTE ", reglement CPT : acceptes par le pilote.");
	}
	asset(ACTIF);
	TradeMode &= ~TR_PHANTOM;    // un vrai trade : c'est le but de l'essai
	if (is(INITRUN)) return;
	if (g_envoye || !g_compteOk) return;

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

	g_envoye = 1;                // posés AVANT l'envoi : une seule tentative, quoi qu'il arrive
	file_append(TEMOIN, strf("ordre %d x %s limite %.2f\n", QUANTITE, ACTIF, (double)limite));
	if (file_date(TEMOIN) <= 0) { quit("AZ_Ordre : temoin non ecrit, aucun ordre (verrou du script)."); return; }
	// Compte et règlement redemandés juste avant l'envoi : une reconnexion du pilote depuis l'INITRUN
	// les aurait remis sur le compte principal.
	if (!(brokerCommand(CA_BOURSE_COMPTES, (void*)COMPTE) > 0 && brokerCommand(CA_BOURSE_REGLEMENT, (void*)"CPT") > 0)) {
		quit("AZ_Ordre : compte " COMPTE " ou reglement CPT refuse par le pilote juste avant l'envoi, aucun ordre.");
		return;
	}
	TradeMode |= TR_GTC;
	Lots = QUANTITE;
	OrderLimit = limite;
	printf("\n[AZ_Ordre] ACHAT LIMITE %d x %s a %.2f (cours %.2f, montant %.2f EUR), GTC, compte " COMPTE ", CPT",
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
	// TradeIsPending vise d'abord les entrées gérées par Zorro : pour un ordre limité transmis au
	// broker, son sens reste à confirmer. Sans lui, on n'affirme rien : vérification sur le site.
	printf("\n[AZ_Ordre] etat Zorro du trade : TradeIsPending=%d TradeIsOpen=%d", TradeIsPending ? 1 : 0, TradeIsOpen ? 1 : 0);
	if (TradeIsPending)
		printf("\n[AZ_Ordre] ordre en attente selon Zorro : VERIFIER SUR LE SITE qu'il n'est pas execute.");
	else
		printf("\n[AZ_Ordre] !!! etat de l'ordre NON DETERMINE par Zorro : VERIFIER SUR LE SITE. S'il est execute, ne PAS cliquer Stop.");
}
