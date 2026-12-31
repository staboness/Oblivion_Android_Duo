'use strict';

// Only look up interface captions. Names and descriptions belong to the game.
(() => {
  const languages = ['ru', 'de', 'fr', 'es', 'it', 'pl'];
  const labels = {
    'Health': ['Здоровье', 'Leben', 'Santé', 'Salud', 'Salute', 'Zdrowie'],
    'Magicka': ['Магия', 'Magie', 'Magie', 'Magia', 'Magicka', 'Magia'],
    'Fatigue': ['Запас сил', 'Ausdauer', 'Fatigue', 'Fatiga', 'Fatica', 'Kondycja'],
    'Weapon': ['Оружие', 'Waffe', 'Arme', 'Arma', 'Arma', 'Broń'],
    'Unarmed': ['Без оружия', 'Unbewaffnet', 'À mains nues', 'Sin armas', 'A mani nude', 'Bez broni'],
    'No spell selected': ['Не выбрано', 'Kein Zauber', 'Aucun sort', 'Sin hechizo', 'Nessun incantesimo', 'Brak zaklęcia'],
    'Arcane Tools': ['Тайные силы', 'Arkanes', 'Arcanes', 'Arcanos', 'Arcani', 'Arkana'],
    'Character': ['Персонаж', 'Charakter', 'Personnage', 'Personaje', 'Personaggio', 'Postać'],
    'Inventory': ['Инвентарь', 'Inventar', 'Inventaire', 'Inventario', 'Inventario', 'Ekwipunek'],
    'Magic': ['Магия', 'Magie', 'Magie', 'Magia', 'Magia', 'Magia'],
    'Map & Quests': ['Карта и цели', 'Karte & Quests', 'Carte et quêtes', 'Mapa y misiones', 'Mappa e missioni', 'Mapa i zadania'],
    'Profile': ['Сводка', 'Profil', 'Profil', 'Perfil', 'Profilo', 'Profil'],
    'Attributes': ['Параметры', 'Attribute', 'Attributs', 'Atributos', 'Attributi', 'Atrybuty'],
    'Skills': ['Навыки', 'Fertigkeiten', 'Talents', 'Habilidades', 'Abilità', 'Umiejętności'],
    'Factions': ['Фракции', 'Fraktionen', 'Factions', 'Facciones', 'Fazioni', 'Frakcje'],
    'Statistics': ['Статистика', 'Statistik', 'Statistiques', 'Estadísticas', 'Statistiche', 'Statystyki'],
    'All': ['Все', 'Alle', 'Tout', 'Todo', 'Tutti', 'Wszystko'],
    'Weapons': ['Оружие', 'Waffen', 'Armes', 'Armas', 'Armi', 'Broń'],
    'Apparel': ['Одежда', 'Kleidung', 'Vêtements', 'Atuendo', 'Abiti', 'Odzież'],
    'Alchemy': ['Алхимия', 'Alchemie', 'Alchimie', 'Alquimia', 'Alchimia', 'Alchemia'],
    'Misc.': ['Разное', 'Sonstiges', 'Divers', 'Varios', 'Varie', 'Różne'],
    'Target': ['На цель', 'Auf Ziel', 'Cible', 'Objetivo', 'Bersaglio', 'Na cel'],
    'Touch': ['Касание', 'Berührung', 'Contact', 'Toque', 'Tocco', 'Dotyk'],
    'Self': ['На себя', 'Selbst', 'Sur soi', 'Propio', 'Su di sé', 'Na siebie'],
    'Active Effects': ['Эффекты', 'Aktive Effekte', 'Effets actifs', 'Efectos activos', 'Effetti attivi', 'Aktywne efekty'],
    'Local Map': ['Местность', 'Umgebung', 'Carte locale', 'Mapa local', 'Zona', 'Okolica'],
    'World Map': ['Мир', 'Weltkarte', 'Monde', 'Mundo', 'Mondo', 'Świat'],
    'Active Quest': ['Цель', 'Aktive Quest', 'Quête active', 'Misión activa', 'Attiva', 'Cel'],
    'Quest target': ['Цель задания', 'Questziel', 'Objectif de quête', 'Objetivo de misión', 'Obiettivo missione', 'Cel zadania'],
    'Current Quests': ['Задания', 'Offene Quests', 'En cours', 'En curso', 'In corso', 'Zadania'],
    'Completed': ['Завершены', 'Erledigt', 'Terminées', 'Completadas', 'Completate', 'Ukończone'],
    'Armor': ['Броня', 'Schutz', 'Armure', 'Armad.', 'Armatura', 'Pancerz'],
    'Damage': ['Урон', 'Schaden', 'Dégâts', 'Daño', 'Danno', 'Obraż.'],
    'Weight': ['Вес', 'Gewicht', 'Poids', 'Peso', 'Peso', 'Waga'],
    'Value': ['Цена', 'Wert', 'Valeur', 'Valor', 'Valore', 'Wartość'],
    'Power': ['Сила', 'Stärke', 'Puiss.', 'Poder', 'Potere', 'Moc'],
    'Time': ['Время', 'Zeit', 'Temps', 'Tiempo', 'Tempo', 'Czas'],
    'Duration': ['Длительность', 'Dauer', 'Durée', 'Duración', 'Durata', 'Czas trwania'],
    'Cost': ['Расход', 'Kosten', 'Coût', 'Coste', 'Costo', 'Koszt'],
    'Magicka cost': ['Расход магии', 'Magiekosten', 'Coût en magie', 'Coste de magia', 'Costo magicka', 'Koszt magii'],
    'Item': ['Предмет', 'Gegenstand', 'Objet', 'Objeto', 'Oggetto', 'Przedmiot'],
    'Effect': ['Эффект', 'Effekt', 'Effet', 'Efecto', 'Effetto', 'Efekt'],
    'Spell': ['Заклинание', 'Zauber', 'Sort', 'Hechizo', 'Incantesimo', 'Zaklęcie'],
    'Equipped': ['Надето', 'Angelegt', 'Équipé', 'Equipado', 'Equipaggiato', 'Założono'],
    'Stolen': ['Краденое', 'Gestohlen', 'Volé', 'Robado', 'Rubato', 'Kradzione'],
    'Charge': ['Заряд', 'Ladung', 'Charge', 'Carga', 'Carica', 'Ładunek'],
    'Condition': ['Состояние', 'Zustand', 'État', 'Estado', 'Condizione', 'Stan'],
    'Quantity': ['Количество', 'Anzahl', 'Quantité', 'Cantidad', 'Quantità', 'Ilość'],
    'Drop item': ['Выбросить', 'Ablegen', 'Jeter', 'Soltar', 'Lascia', 'Wyrzuć'],
    'Close details': ['Закрыть', 'Schließen', 'Fermer', 'Cerrar', 'Chiudi', 'Zamknij'],
    'No entries': ['Нет записей', 'Keine Einträge', 'Aucune entrée', 'Sin entradas', 'Nessuna voce', 'Brak wpisów'],
    'Map unavailable': ['Карта недоступна', 'Keine Karte', 'Carte indisponible', 'Mapa no disponible', 'Mappa non disponibile', 'Brak mapy'],
    'List limit reached. Choose a narrower category.': ['Слишком много записей. Уточни категорию.', 'Bitte Kategorie eingrenzen.', 'Précisez la catégorie.', 'Limita la categoría.', 'Scegli una categoria più specifica.', 'Wybierz węższą kategorię.'],
  };
  let column = -1;
  const text = key => labels[key]?.[column] || key;
  window.duoText = text;
  window.setDuoLanguage = language => {
    column = languages.indexOf(language);
    document.documentElement.lang = column < 0 ? 'en' : language;
    for (const element of document.querySelectorAll('[data-caption]')) {
      const label = text(element.dataset.caption);
      // Resource counters are separate output nodes updated by the HUD.
      element.firstChild.nodeValue = label + (element.childElementCount ? ' ' : '');
    }
    const directions = {
      ru: 'С СВ В ЮВ Ю ЮЗ З СЗ', de: 'N NO O SO S SW W NW', fr: 'N NE E SE S SO O NO',
      es: 'N NE E SE S SO O NO', it: 'N NE E SE S SO O NO',
    };
    const compass = (directions[language] || 'N NE E SE S SW W NW').split(' ');
    document.querySelectorAll('#compass-ticks span:not(.minor)').forEach((tick, i) => tick.textContent = compass[i]);
  };
})();
