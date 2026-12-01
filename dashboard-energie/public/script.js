
  // ===================== CONFIGURATION =====================
  const AUTH_ACTIVEE = true;

  const CLE_API_WEB = "AIzaSyCJjnv1q-OpFTKgIxSyMzA7H10ug0CgkSs";

  firebase.initializeApp({
    apiKey: CLE_API_WEB,
    authDomain: "gestion-energie-5c418.firebaseapp.com",
    databaseURL: "https://gestion-energie-5c418-default-rtdb.europe-west1.firebasedatabase.app"
  });

  const db = firebase.database();

  // ===================== ECOUTES FIREBASE =====================
  const abonnements = [];

  function abonner(chemin, ok, err, limite) {
    abonnements.push(() => {
      let r = db.ref(chemin);
      if (limite) r = r.limitToLast(limite);
      r.on("value", ok, err || undefined);
    });
  }

  let demarre = false;

  function demarrer() {
    if (demarre) return;
    demarre = true;
    abonnements.forEach((f) => f());
  }

  const $ = (id) => document.getElementById(id);
  const num = (v) => Number(v || 0);

  let climAutoriseeActuelle = true;
  let commandeEnCours = false;

  // ===================== TEMPS REEL : /salle =====================
  let derniereMajEsp = 0;
  let decalageServeur = 0;
  let modeDemoActif = false;

  abonner(".info/serverTimeOffset", (snap) => {
    decalageServeur = snap.val() || 0;
  });

  function majStatut() {
    if (!derniereMajEsp) return;

    const age = Math.max(0, Math.round((Date.now() + decalageServeur - derniereMajEsp) / 1000));
    const suffixe = modeDemoActif ? " · MODE DÉMO" : "";

    if (age > 20) {
      $("dot").className = "dot err";
      $("statut").innerText = "ESP32 HORS LIGNE depuis " +
        (age >= 120 ? Math.round(age / 60) + " min" : age + " s") + suffixe;
    } else {
      $("dot").className = "dot on";
      $("statut").innerText = "ESP32 en ligne · mesure il y a " + age + " s" + suffixe;
    }

    $("maj").innerText = new Date(derniereMajEsp).toLocaleTimeString("fr-FR", {
      timeZone: "Africa/Casablanca"
    });
  }

  setInterval(majStatut, 2000);

  abonner("salle", (snapshot) => {
    const d = snapshot.val();

    if (!d) {
      $("statut").innerText = "Aucune donnée trouvée dans /salle";
      return;
    }

    modeDemoActif = !!d.modeDemo;
    derniereMajEsp = d.maj || 0;

    if (derniereMajEsp) {
      majStatut();
    } else {
      $("dot").className = "dot on";
      $("statut").innerText = "Connecté à Firebase (horodatage de l'ESP32 absent)";
    }

    $("nomSalle").innerText = d.nom || "Salle Entreprise";
    $("temp").innerText = num(d.temperature).toFixed(1);
    $("hum").innerText = num(d.humidite).toFixed(0);

    $("puissance").innerText = num(d.puissanceTotaleW).toFixed(0);
    $("pClim").innerText = num(d.puissanceClimW).toFixed(0);
    $("pLampe").innerText = num(d.puissanceLampeW).toFixed(0);
    $("pOrdi").innerText = num(d.puissanceOrdiW).toFixed(0);

    $("cout").innerText = num(d.coutCumuleDH).toFixed(2);
    $("energie").innerText = fmt(num(d.energieTotaleKwh) * 1000);
    $("tarif").innerText = num(d.tarifDhKwh).toFixed(3);
    $("profilTarif").innerText = d.profilTarif || "";

    $("presence").innerText = d.presence ? "Détectée" : "Vide";
    $("tilePresence").className = "tile " + (d.presence ? "green" : "grey");

    $("climEtat").innerText = d.climProtection
      ? "En attente"
      : (d.climActive ? "ON ❄️" : "OFF");

    $("lampeEtat").innerText = d.lampeOn ? "ON 💡" : "OFF";
    $("ordiEtat").innerText = d.ordiOn ? "ON 💻" : "OFF";

    const climOk = (d.climAutorisee !== false);

    setEq("Lampe", d.lampeOn, num(d.puissanceLampeW),
      d.lampeOn ? "Allumée" : "Éteinte", false);

    setEq("Clim", d.climActive, num(d.puissanceClimW),
      !climOk ? "Bloquée" :
      (d.climProtection ? "⏳ Protection compresseur" :
      (d.climActive ? "En marche" : "Arrêtée")),
      !climOk || !!d.climProtection);

    setEq("Ordi", d.ordiOn, num(d.puissanceOrdiW),
      d.ordiHorsHoraires ? "⚠️ Hors horaires" :
      (d.ordiOn ? "Allumé" : "Éteint"),
      !!d.ordiHorsHoraires);

    climAutoriseeActuelle = (d.climAutorisee !== false);

    if (!commandeEnCours) {
      $("btnClim").innerText = climAutoriseeActuelle
        ? "❄️ Clim AUTORISÉE (bloquer)"
        : "🚫 Clim BLOQUÉE (autoriser)";

      $("btnClim").style.background =
        climAutoriseeActuelle ? "#0284c7" : "#d97706";
    }

    const etat = d.etatSupervision || "Normal";
    $("etat").innerText = etat;
    $("etat").className = "badge " + (etat === "Normal" ? "ok" : "alert");

  }, (error) => {
    $("dot").className = "dot err";
    $("statut").innerText = "Erreur Firebase : " + error.message;
  });

  // ===================== HISTORIQUE PAR MOIS =====================
  const NOMS_MOIS = [
    "janv.", "févr.", "mars", "avr.", "mai", "juin",
    "juil.", "août", "sept.", "oct.", "nov.", "déc."
  ];

  let historique = {};
  let mode = "dh";
  let afficherDemo = true;

  function basculerDemo() {
    afficherDemo = !afficherDemo;
    $("bDemo").innerText = afficherDemo ? "Masquer la démo" : "Afficher la démo";
    dessiner();
  }

  abonner("historique", (snap) => {
    historique = snap.val() || {};
    dessiner();
    majEquipementsMois();
  });

  function setEq(nom, actif, p, label, bloque) {
    const e = $("eq" + nom + "Etat");

    e.innerText = label;
    e.className = "eq-badge " +
      (bloque ? "bloque" : (actif ? "on" : "off"));

    $("eq" + nom + "P").innerText = p.toFixed(0);
    $("eq" + nom).className = "eq" + (actif ? " actif" : "");
  }

  function majEquipementsMois() {
    const now = new Date();
    const cle = now.getFullYear() + "-" +
      String(now.getMonth() + 1).padStart(2, "0");

    const h = historique[cle] || {};

    $("eqLampeE").innerText =
      fmt(num(h.energieLampeKwh) * 1000) + " Wh · " +
      fmt(num(h.coutLampeDH)) + " DH";

    $("eqClimE").innerText =
      fmt(num(h.energieClimKwh) * 1000) + " Wh · " +
      fmt(num(h.coutClimDH)) + " DH";

    $("eqOrdiE").innerText =
      fmt(num(h.energieOrdiKwh) * 1000) + " Wh · " +
      fmt(num(h.coutOrdiDH)) + " DH";
  }

  function changerMode(m) {
    mode = m;

    $("mDH").className = (m === "dh") ? "actif" : "";
    $("mKWH").className = (m === "kwh") ? "actif" : "";

    $("titreGraph").innerText = (m === "dh")
      ? "Répartition du montant estimé (DH) par mois"
      : "Répartition de l'énergie consommée (Wh) par mois";

    dessiner();
  }

  function listeMois() {
    const res = [];
    const now = new Date();

    for (let i = 11; i >= 0; i--) {
      const dt = new Date(now.getFullYear(), now.getMonth() - i, 1);

      const cle = dt.getFullYear() + "-" +
        String(dt.getMonth() + 1).padStart(2, "0");

      res.push({
        cle: cle,
        label: NOMS_MOIS[dt.getMonth()] + " " + dt.getFullYear()
      });
    }

    return res;
  }

  function arrondiSup(m) {
    const p = Math.pow(10, Math.floor(Math.log10(m)));
    return Math.ceil(m / p) * p;
  }

  function fmt(v) {
    if (v === 0) return "0";

    const d = v >= 100 ? 0 : v >= 10 ? 1 :
      v >= 1 ? 2 : v >= 0.1 ? 3 : 4;

    return Number(v.toFixed(d)).toLocaleString("fr-FR", {
      maximumFractionDigits: d
    });
  }

  function dessiner() {
    const barres = $("bars");
    const grille = $("gridZone");
    const labels = $("xlabels");
    const tip = $("tooltip");

    barres.innerHTML = "";
    grille.innerHTML = "";
    labels.innerHTML = "";

    const unite = (mode === "dh") ? "DH" : "Wh";
    const facteur = (mode === "dh") ? 1 : 1000;

    const champs = (mode === "dh")
      ? {
          clim: "coutClimDH",
          lampe: "coutLampeDH",
          autres: "coutOrdiDH"
        }
      : {
          clim: "energieClimKwh",
          lampe: "energieLampeKwh",
          autres: "energieOrdiKwh"
        };

    const mois = listeMois().map((m) => {
      const h = historique[m.cle] || {};
      const f = (h.demo && !afficherDemo) ? 0 : facteur;

      return {
        label: m.label,
        demo: !!h.demo,
        clim: num(h[champs.clim]) * f,
        lampe: num(h[champs.lampe]) * f,
        autres: num(h[champs.autres]) * f
      };
    });

    $("noteDemo").style.display =
      (afficherDemo && mois.some((m) => m.demo)) ? "block" : "none";

    $("empty").style.display =
      (Object.keys(historique).length === 0) ? "flex" : "none";

    const maxVal = Math.max(
      0,
      ...mois.map(m => m.clim + m.lampe + m.autres)
    );

    const axeMax = maxVal > 0
      ? arrondiSup(maxVal)
      : 10;

    for (let i = 0; i <= 4; i++) {
      const pct = (i / 4) * 100;

      const l = document.createElement("div");
      l.className = "grid-line";
      l.style.bottom = pct + "%";

      const t = document.createElement("div");
      t.className = "grid-label";
      t.style.bottom = pct + "%";
      t.innerText = fmt(axeMax * i / 4);

      grille.appendChild(l);
      grille.appendChild(t);
    }

    mois.forEach((m) => {
      const col = document.createElement("div");
      col.className = "col";

      if (m.demo) col.style.opacity = "0.45";

      const totalMois = m.clim + m.lampe + m.autres;

      const etiquette = document.createElement("div");
      etiquette.className = "val";
      etiquette.textContent = totalMois > 0 ? fmt(totalMois) : "";
      col.appendChild(etiquette);

      [
        ["autres", "var(--pink)"],
        ["lampe", "var(--orange)"],
        ["clim", "var(--yellow)"]
      ].forEach(([k, c]) => {
        const s = document.createElement("div");
        s.className = "seg";
        s.style.background = c;
        s.style.height = (m[k] / axeMax * 100) + "%";
        col.appendChild(s);
      });

      col.addEventListener("mouseenter", () => {
        const total = m.clim + m.lampe + m.autres;

        tip.innerHTML =
          "<strong>" + m.label +
          (m.demo ? " (démonstration)" : "") +
          " — " + fmt(total) + " " + unite + "</strong><br>" +
          "<span class='sq' style='background:var(--yellow)'></span>Climatisation : " +
          fmt(m.clim) + " " + unite + "<br>" +
          "<span class='sq' style='background:var(--orange)'></span>Éclairage : " +
          fmt(m.lampe) + " " + unite + "<br>" +
          "<span class='sq' style='background:var(--pink)'></span>Ordinateur : " +
          fmt(m.autres) + " " + unite;

        tip.style.display = "block";

        const plot = $("plot").getBoundingClientRect();
        const r = col.getBoundingClientRect();

        let left = r.left - plot.left + r.width / 2 + 10;

        if (left + 240 > plot.width) {
          left = r.left - plot.left - 240;
        }

        tip.style.left = left + "px";
        tip.style.top = "20px";
      });

      col.addEventListener("mouseleave", () => {
        tip.style.display = "none";
      });

      barres.appendChild(col);

      const x = document.createElement("span");
      x.innerText = m.label;
      labels.appendChild(x);
    });
  }

  dessiner();

  // ===================== DONNEES DE DEMONSTRATION =====================
  function chargerDemo() {
    const maj = {};
    const now = new Date();

    for (let i = 6; i >= 1; i--) {
      const dt = new Date(now.getFullYear(), now.getMonth() - i, 1);

      const cle = dt.getFullYear() + "-" +
        String(dt.getMonth() + 1).padStart(2, "0");

      const eClim = 60 + Math.random() * 90;
      const eLampe = 5 + Math.random() * 12;
      const eAutres = 8 + Math.random() * 25;
      const tarif = 0.95 + Math.random() * 0.25;

      maj[cle] = {
        demo: true,
        energieClimKwh: +eClim.toFixed(2),
        energieLampeKwh: +eLampe.toFixed(2),
        energieOrdiKwh: +eAutres.toFixed(2),
        energieKwh: +(eClim + eLampe + eAutres).toFixed(2),
        coutClimDH: +(eClim * tarif).toFixed(2),
        coutLampeDH: +(eLampe * tarif).toFixed(2),
        coutOrdiDH: +(eAutres * tarif).toFixed(2),
        coutDH: +((eClim + eLampe + eAutres) * tarif).toFixed(2)
      };
    }

    db.ref("historique").update(maj);
  }

  function supprimerDemo() {
    const maj = {};

    Object.keys(historique).forEach((cle) => {
      if (historique[cle] && historique[cle].demo) {
        maj[cle] = null;
      }
    });

    db.ref("historique").update(maj);
  }

  // ===================== COMMANDES DE CLIMATISATION =====================
  function toggleClim() {
    const utilisateur = firebase.auth().currentUser;

    if (!utilisateur) {
      $("messageCommande").innerText =
        "Veuillez vous connecter pour commander la climatisation.";
      return;
    }

    if (commandeEnCours) return;

    commandeEnCours = true;
    $("btnClim").disabled = true;
    $("btnClim").innerText = "Envoi de la commande...";
    $("messageCommande").innerText =
      "Envoi de la commande à l'ESP32...";

    const nouvelleAutorisation = !climAutoriseeActuelle;

    db.ref("commandes/climAutorisee").set(nouvelleAutorisation)
      .then(() => {
        $("messageCommande").innerText = nouvelleAutorisation
          ? "✅ Commande envoyée : climatisation autorisée."
          : "✅ Commande envoyée : climatisation bloquée.";

        climAutoriseeActuelle = nouvelleAutorisation;

        $("btnClim").innerText = climAutoriseeActuelle
          ? "❄️ Clim AUTORISÉE (bloquer)"
          : "🚫 Clim BLOQUÉE (autoriser)";

        $("btnClim").style.background =
          climAutoriseeActuelle ? "#0284c7" : "#d97706";
      })
      .catch((error) => {
        $("messageCommande").innerText =
          "❌ Erreur lors de la commande : " + error.message;
      })
      .finally(() => {
        commandeEnCours = false;
        $("btnClim").disabled = false;
      });
  }

  // ===================== JOURNAL DES ALERTES =====================
  const ICONES_ALERTE = {
    "Surconsommation": "⚡",
    "Gaspillage": "♻️",
    "PC hors horaires": "🕒"
  };

  abonner("alertes", (snap) => {
    const data = snap.val() || {};

    const liste = Object.keys(data)
      .map((k) => data[k])
      .filter((a) => a && a.ts)
      .sort((a, b) => b.ts - a.ts);

    const now = new Date();
    const debutMois = new Date(
      now.getFullYear(),
      now.getMonth(),
      1
    ).getTime();

    $("nbAlertes").innerText =
      liste.filter((a) => a.ts >= debutMois).length;

    const zone = $("listeAlertes");
    zone.innerHTML = "";

    if (liste.length === 0) {
      zone.innerHTML =
        "<div class='alerte-vide'>Aucune alerte enregistrée.</div>";
      return;
    }

    liste.slice(0, 30).forEach((a) => {
      const d = new Date(a.ts);

      const ligne = document.createElement("div");
      ligne.className = "alerte";

      const quand = document.createElement("span");
      quand.className = "quand";
      quand.textContent = d.toLocaleString("fr-FR", {
        timeZone: "Africa/Casablanca",
        day: "2-digit",
        month: "2-digit",
        hour: "2-digit",
        minute: "2-digit"
      });

      const type = document.createElement("span");
      type.className = "type";
      type.textContent =
        (ICONES_ALERTE[a.type] || "🔔") + " " +
        (a.type || "Alerte");

      const msg = document.createElement("span");
      msg.className = "msg";
      msg.textContent = a.message || "";

      ligne.appendChild(quand);
      ligne.appendChild(type);
      ligne.appendChild(msg);

      zone.appendChild(ligne);
    });

  }, (err) => {
    $("listeAlertes").innerHTML =
      "<div class='alerte-vide'>Erreur : " + err.message + "</div>";
  }, 100);

  // ===================== CONNEXION =====================
  function seConnecter() {
    $("loginErreur").innerText = "";

    firebase.auth()
      .signInWithEmailAndPassword(
        $("loginEmail").value,
        $("loginMdp").value
      )
      .catch((e) => {
        $("loginErreur").innerText =
          "Connexion refusée : " + e.message;
      });
  }

  function seDeconnecter() {
    firebase.auth().signOut().then(() => location.reload());
  }

  // ===================== DEMARRAGE =====================
  if (AUTH_ACTIVEE) {
    $("blocDemo").style.display = "none";

    firebase.auth().onAuthStateChanged((u) => {
      if (u) {
        $("login").style.display = "none";
        $("btnDeco").style.display = "inline-block";
        demarrer();
      } else {
        $("login").style.display = "flex";
      }
    });
  } else {
    demarrer();
  }
