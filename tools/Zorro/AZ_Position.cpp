// AZ_Position.cpp : script d'essai de -stop fermer sur une position EXÉCUTÉE (docs/Validation-VM.md,
// « Essais A et B »).
//
// !!! ACHÈTE VRAIMENT DES ACTIONS !!! Décision explicite du demandeur requise.
// Le compte Demo de Zorro ne protège de rien : le pilote CA-Bourse l'ignore.
//
// Ce qu'il fait, une seule fois, en mode Trade et en séance :
//   - UN ordre d'ACHAT À COURS LIMITÉ, limite ~ECART_PCT % AU-DESSUS du cours, pour être exécuté tout
//     de suite ; quantité calculée pour un montant proche de MONTANT_CIBLE ;
//   - ordre « jour » (pas de TR_GTC) : selon le développeur du pilote (V3.50.3), le pilote attend
//     l'exécution (SET_WAIT, 30 s par défaut) ; non exécuté dans ce délai, il est annulé, Zorro
//     n'ouvre pas de trade et le script s'arrête ; exécution partielle possible
//     (CA_ORDER_TIMEOUT_CANCEL … execute=x/y) : le trade, puis la clôture, portent sur x titres ;
//   - il ne ferme rien, ne fixe ni Stop, ni TakeProfit, ni LifeTime : la position reste ouverte
//     jusqu'au Stop. OrderLimit est remis à 0 après l'achat : au Stop, la clôture part AU MARCHÉ
//     (limite 0, d'après le développeur du pilote) : HYPOTHÈSE à observer (CA_CLOSE_PLACED limite=0),
//     Zorro pouvant passer une autre limite à la fermeture ; compte de l'achat, lu dans le registre.
// But : observer -stop fermer (Oui à « Close open trades? ») sur une position exécutée.
//
// Verrous :
//   1. ESSAI_AUTORISE vaut 0 dans le dépôt : le script ne fait rien. Le passer à 1 localement pour
//      compiler l'essai, ne jamais commiter cette modification ;
//   2. ordre toujours limité, limite > cours et au plus ECART_PCT % au-dessus, montant entre
//      MONTANT_MIN et MONTANT_MAX, séance vérifiée (heure de Paris ; jours fériés NON connus),
//      jamais fantôme ;
//   3. UN SEUL ORDRE, même si Zorro est relancé : le témoin TEMOIN est écrit AVANT enterLong ; s'il
//      existe au démarrage, le script quitte sans rien faire. Le supprimer à la main pour refaire
//      un essai ;
//   4. côté plugin : AllowOrderPlacement=1 pendant l'essai, Stop compris (la vente de clôture est
//      un ordre : à 0, CA_CLOSE_FAILED et la position reste ouverte).
// Compte des ordres : CTO_CA, au comptant (CPT), par les commandes 4030/4032 du pilote CA-Bourse,
// comme AZ_Ordre. Tout autre plugin les refuse : le script quitte alors sans ordre.
// Zorro64 n'exécute pas de lite-C : compiler en DLL (Strategy).
#include <zorro.h>

#define ESSAI_AUTORISE 0         // 0 = AUCUN ORDRE (valeur du dépôt). 1 = essai réel, localement.
#define ACTIF "FR0013227113"     // SOITEC (SOI), Euronext Paris, par son ISIN
#define ECART_PCT 1.0            // limite à 1 % au-dessus du cours : exécution immédiate attendue
#define MONTANT_CIBLE 750.0      // euros, avant arrondi de la quantité : marge sur 500-1000 du pilote
                                 // (contrôle quantité x limite, CA_ORDER_LIMIT_REFUSED hors bornes)
#define MONTANT_MIN 520.0        // euros : pilote CA-Bourse 500-1000, avec une marge
#define MONTANT_MAX 1000.0
#define TEMOIN "Data\\AZ_Position.envoye"   // témoin persistant : un seul ordre, toutes sessions
#define CA_BOURSE_COMPTES   4030   // = CA_Bourse_Comptes : compte des ordres suivants
#define CA_BOURSE_REGLEMENT 4032   // = CA_Bourse_Reglement : "CPT" / "SRD" / ""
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
	// Rien en EXITRUN : la clôture au Stop est l'objet de l'essai, le script n'y touche pas.
	if (is(EXITRUN)) return;
	if (is(INITRUN)) { g_envoye = 0; g_compteOk = 0; }
	BarPeriod = 1;
	LookBack = 0;

	if (!is(TRADEMODE)) { quit("AZ_Position : a lancer en mode Trade seulement."); return; }
	if (!ESSAI_AUTORISE) { quit("AZ_Position : ESSAI_AUTORISE a 0, aucun ordre (verrou du script)."); return; }
	if (is(INITRUN)) {
		if (file_date(TEMOIN) > 0) {
			g_envoye = 1;
			quit("AZ_Position : un ordre a deja ete envoye (temoin Data\\AZ_Position.envoye). Aucun nouvel ordre.");
			return;
		}
		g_compteOk = brokerCommand(CA_BOURSE_COMPTES, (void*)COMPTE) > 0
		          && brokerCommand(CA_BOURSE_REGLEMENT, (void*)"CPT") > 0;
		if (!g_compteOk) {
			g_envoye = 1;
			quit("AZ_Position : compte " COMPTE " ou reglement CPT refuse par le pilote, aucun ordre.");
			return;
		}
		printf("\n[AZ_Position] compte des ordres " COMPTE ", reglement CPT : acceptes par le pilote.");
	}
	asset(ACTIF);
	TradeMode &= ~(TR_PHANTOM | TR_GTC);   // un vrai trade, ordre « jour »
	Stop = TakeProfit = Trail = 0;
	LifeTime = 0;
	if (is(INITRUN)) return;
	if (g_envoye || !g_compteOk) return;

	// Trade repris d'une session précédente : on le garde tel quel, sans nouvel ordre.
	int repris = 0;
	for (open_trades) ++repris;
	if (repris > 0) {
		g_envoye = 1;
		printf("\n[AZ_Position] %d trade(s) repris de la session precedente : AUCUN nouvel ordre.", repris);
		return;
	}
	if (!seance()) { g_envoye = 1; quit("AZ_Position : hors seance (9:05-17:25 Paris, lundi-vendredi), aucun ordre."); return; }

	const var cours = priceClose(0);
	if (!(cours > 0)) return;    // pas encore de cours : barre suivante
	const var limite = ceil(cours * (1. + ECART_PCT / 100.) * 100.) / 100.;   // arrondie vers le HAUT
	const int quantite = (int)floor(MONTANT_CIBLE / limite);
	const var montant = quantite * limite;
	if (LotAmount != 1 || quantite < 1 || montant < MONTANT_MIN || montant > MONTANT_MAX
	    || !(limite > cours) || limite > cours * (1. + 2. * ECART_PCT / 100.)) {
		g_envoye = 1;
		printf("\n[AZ_Position] verifications refusees : cours %.2f, limite %.2f, LotAmount %.0f, quantite %d, montant %.2f",
		       (double)cours, (double)limite, (double)LotAmount, quantite, (double)montant);
		quit("AZ_Position : verifications refusees, aucun ordre.");
		return;
	}

	g_envoye = 1;                // posés AVANT l'envoi : une seule tentative, quoi qu'il arrive
	file_append(TEMOIN, strf("achat %d x %s limite %.2f\n", quantite, ACTIF, (double)limite));
	if (file_date(TEMOIN) <= 0) { quit("AZ_Position : temoin non ecrit, aucun ordre (verrou du script)."); return; }
	// Compte et règlement redemandés juste avant l'envoi (une reconnexion remet le compte principal).
	if (!(brokerCommand(CA_BOURSE_COMPTES, (void*)COMPTE) > 0 && brokerCommand(CA_BOURSE_REGLEMENT, (void*)"CPT") > 0)) {
		quit("AZ_Position : compte " COMPTE " ou reglement CPT refuse par le pilote juste avant l'envoi, aucun ordre.");
		return;
	}
	Lots = quantite;
	OrderLimit = limite;
	printf("\n[AZ_Position] ACHAT LIMITE %d x %s a %.2f (cours %.2f, montant max %.2f EUR), jour, compte " COMPTE ", CPT",
	       quantite, ACTIF, (double)limite, (double)cours, (double)montant);
	TRADE* t = enterLong();
	OrderLimit = 0;              // la clôture au Stop doit partir au marché
	if (!t) {
		quit("AZ_Position : ordre non execute dans l'attente du pilote, refuse ou non transmis (voir le journal du pilote). Aucun autre essai.");
		return;
	}
	ThisTrade = t;
	if (TradeIsPhantom) {
		printf("\n[AZ_Position] !!! trade FANTOME : l'essai n'est pas probant (TR_PHANTOM actif ?).");
		return;
	}
	// TradeIsOpen ne prouve pas l'exécution (étape 2b) : on rapporte l'état de Zorro, sans affirmer.
	printf("\n[AZ_Position] trade ouvert selon Zorro (TradeIsOpen=%d TradeIsPending=%d, %.0f lot(s) a %.2f) : VERIFIER l'execution SUR LE SITE.",
	       TradeIsOpen ? 1 : 0, TradeIsPending ? 1 : 0, (double)TradeLots, (double)TradePriceOpen);
	printf("\n[AZ_Position] Stop seulement quand les actions sont dans le portefeuille " COMPTE " du site.");
}
