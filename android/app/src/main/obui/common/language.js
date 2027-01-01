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
    'Blade - One Hand': ['Одноручный клинок', 'Einhändige Klinge', 'Lame à une main', 'Hoja de una mano', 'Lama a una mano', 'Ostrze jednoręczne'],
    'Blade - Two Hand': ['Двуручный клинок', 'Zweihändige Klinge', 'Lame à deux mains', 'Hoja de dos manos', 'Lama a due mani', 'Ostrze dwuręczne'],
    'Blunt - One Hand': ['Одноручное дробящее', 'Einhand-Schlagwaffe', 'Arme contondante à une main', 'Arma contundente de una mano', 'Contundente a una mano', 'Obuch jednoręczny'],
    'Blunt - Two Hand': ['Двуручное дробящее', 'Zweihand-Schlagwaffe', 'Arme contondante à deux mains', 'Arma contundente de dos manos', 'Contundente a due mani', 'Obuch dwuręczny'],
    'Staff': ['Посох', 'Stab', 'Bâton', 'Bastón', 'Bastone', 'Kostur'],
    'Bow': ['Лук', 'Bogen', 'Arc', 'Arco', 'Arco', 'Łuk'],
    'Heavy armor': ['Тяжёлые доспехи', 'Schwere Rüstung', 'Armure lourde', 'Armadura pesada', 'Armatura pesante', 'Ciężki pancerz'],
    'Light armor': ['Лёгкие доспехи', 'Leichte Rüstung', 'Armure légère', 'Armadura ligera', 'Armatura leggera', 'Lekki pancerz'],
    'Scroll': ['Свиток', 'Schriftrolle', 'Parchemin', 'Pergamino', 'Pergamena', 'Zwój'],
    'Book': ['Книга', 'Buch', 'Livre', 'Libro', 'Libro', 'Księga'],
    'Clothing': ['Одежда', 'Kleidung', 'Vêtements', 'Ropa', 'Abiti', 'Ubrania'],
    'Alchemy apparatus': ['Алхимический прибор', 'Alchemiegerät', 'Appareil d’alchimie', 'Equipo de alquimia', 'Strumento alchemico', 'Przyrząd alchemiczny'],
    'Ingredient': ['Ингредиент', 'Zutat', 'Ingrédient', 'Ingrediente', 'Ingrediente', 'Składnik'],
    'Light': ['Источник света', 'Lichtquelle', 'Éclairage', 'Luz', 'Luce', 'Światło'],
    'Miscellaneous': ['Разное', 'Sonstiges', 'Divers', 'Varios', 'Varie', 'Różne'],
    'Ammunition': ['Боеприпасы', 'Munition', 'Munitions', 'Munición', 'Munizioni', 'Amunicja'],
    'Soul gem': ['Камень душ', 'Seelenstein', 'Gemme spirituelle', 'Gema de alma', 'Gemma dell’anima', 'Kamień duszy'],
    'Key': ['Ключ', 'Schlüssel', 'Clé', 'Llave', 'Chiave', 'Klucz'],
    'Potion': ['Зелье', 'Trank', 'Potion', 'Poción', 'Pozione', 'Mikstura'],
    'Sigil stone': ['Сигильский камень', 'Siegelstein', 'Pierre sigillaire', 'Piedra sigilo', 'Pietra del sigillo', 'Kamień pieczęci'],
    'Ignores normal weapon resistance': ['Игнорирует сопротивление обычному оружию', 'Ignoriert Resistenz gegen normale Waffen', 'Ignore la résistance aux armes normales', 'Ignora la resistencia a armas normales', 'Ignora la resistenza alle armi normali', 'Ignoruje odporność na zwykłą broń'],
    'Attack speed': ['Скорость атаки', 'Angriffstempo', 'Vitesse d’attaque', 'Velocidad de ataque', 'Velocità di attacco', 'Szybkość ataku'],
    'Reach': ['Дальность удара', 'Reichweite', 'Portée', 'Alcance', 'Portata', 'Zasięg'],
    'Equipment slot': ['Слот', 'Ausrüstungsplatz', 'Emplacement', 'Posición', 'Posizione', 'Miejsce'],
    'Head': ['Голова', 'Kopf', 'Tête', 'Cabeza', 'Testa', 'Głowa'],
    'Upper body': ['Торс', 'Oberkörper', 'Torse', 'Torso', 'Busto', 'Tułów'],
    'Lower body': ['Ноги', 'Unterkörper', 'Jambes', 'Piernas', 'Gambe', 'Nogi'],
    'Hands': ['Кисти рук', 'Hände', 'Mains', 'Manos', 'Mani', 'Dłonie'],
    'Feet': ['Ступни', 'Füße', 'Pieds', 'Pies', 'Piedi', 'Stopy'],
    'Ring': ['Кольцо', 'Ring', 'Anneau', 'Anillo', 'Anello', 'Pierścień'],
    'Amulet': ['Амулет', 'Amulett', 'Amulette', 'Amuleto', 'Amuleto', 'Amulet'],
    'Shield': ['Щит', 'Schild', 'Bouclier', 'Escudo', 'Scudo', 'Tarcza'],
    'Soul capacity': ['Вместимость души', 'Seelengröße', 'Capacité d’âme', 'Capacidad de alma', 'Capacità anima', 'Pojemność duszy'],
    'Empty': ['Пустой', 'Leer', 'Vide', 'Vacía', 'Vuota', 'Pusty'],
    'Petty': ['Крошечная', 'Winzig', 'Insignifiante', 'Insignificante', 'Minima', 'Drobna'],
    'Lesser': ['Малая', 'Klein', 'Inférieure', 'Menor', 'Minore', 'Mała'],
    'Common': ['Обычная', 'Gewöhnlich', 'Ordinaire', 'Común', 'Comune', 'Zwykła'],
    'Greater': ['Большая', 'Groß', 'Supérieure', 'Mayor', 'Maggiore', 'Duża'],
    'Grand': ['Великая', 'Mächtig', 'Magistrale', 'Grande', 'Suprema', 'Wielka'],
    'Varies': ['Разное', 'Variiert', 'Variable', 'Variable', 'Variabile', 'Różne'],
    'Strength': ['Сила', 'Stärke', 'Force', 'Fuerza', 'Forza', 'Siła'],
    'Intelligence': ['Интеллект', 'Intelligenz', 'Intelligence', 'Inteligencia', 'Intelligenza', 'Inteligencja'],
    'Willpower': ['Сила воли', 'Willenskraft', 'Volonté', 'Voluntad', 'Volontà', 'Siła woli'],
    'Agility': ['Ловкость', 'Geschicklichkeit', 'Agilité', 'Agilidad', 'Agilità', 'Zwinność'],
    'Speed': ['Скорость', 'Schnelligkeit', 'Vitesse', 'Velocidad', 'Velocità', 'Szybkość'],
    'Endurance': ['Выносливость', 'Konstitution', 'Endurance', 'Resistencia', 'Resistenza', 'Wytrzymałość'],
    'Personality': ['Обаяние', 'Charisma', 'Personnalité', 'Personalidad', 'Personalità', 'Osobowość'],
    'Luck': ['Удача', 'Glück', 'Chance', 'Suerte', 'Fortuna', 'Szczęście'],
    'Name': ['Имя', 'Name', 'Nom', 'Nombre', 'Nome', 'Imię'],
    'Race': ['Раса', 'Volk', 'Race', 'Raza', 'Razza', 'Rasa'],
    'Class': ['Класс', 'Klasse', 'Classe', 'Clase', 'Classe', 'Klasa'],
    'Level': ['Уровень', 'Stufe', 'Niveau', 'Nivel', 'Livello', 'Poziom'],
    'Birthsign': ['Знак зодиака', 'Sternzeichen', 'Signe astral', 'Signo', 'Segno', 'Znak zodiaku'],
    'Major Skills': ['Главные навыки', 'Hauptfertigkeiten', 'Talents majeurs', 'Habilidades principales', 'Abilità primarie', 'Umiejętności główne'],
    'Minor Skills': ['Прочие навыки', 'Nebenfertigkeiten', 'Talents mineurs', 'Habilidades secundarias', 'Abilità secondarie', 'Umiejętności poboczne'],
    'Armorer': ['Оружейник', 'Waffenschmied', 'Armurerie', 'Armero', 'Armaiolo', 'Płatnerstwo'],
    'Athletics': ['Атлетика', 'Athletik', 'Athlétisme', 'Atletismo', 'Atletica', 'Atletyka'],
    'Blade': ['Клинки', 'Schwertkampf', 'Lame', 'Cuchilla', 'Lama', 'Ostrza'],
    'Block': ['Блокирование', 'Blocken', 'Parade', 'Bloqueo', 'Parata', 'Blok'],
    'Blunt': ['Дробящее оружие', 'Stumpfe Waffen', 'Arme contondante', 'Despunte', 'Contundente', 'Broń obuchowa'],
    'Hand to Hand': ['Рукопашный бой', 'Nahkampf', 'Corps à corps', 'Mano a mano', 'Corpo a corpo', 'Walka wręcz'],
    'Heavy Armor': ['Тяжёлые доспехи', 'Schwere Rüstung', 'Armure lourde', 'Armadura pesada', 'Armatura pesante', 'Ciężki pancerz'],
    'Alteration': ['Изменение', 'Veränderung', 'Altération', 'Alteración', 'Alterazione', 'Przemiana'],
    'Conjuration': ['Колдовство', 'Beschwörung', 'Invocation', 'Conjuración', 'Evocazione', 'Przywołanie'],
    'Destruction': ['Разрушение', 'Zerstörung', 'Destruction', 'Destrucción', 'Distruzione', 'Zniszczenie'],
    'Illusion': ['Иллюзия', 'Illusion', 'Illusion', 'Ilusión', 'Illusione', 'Iluzja'],
    'Mysticism': ['Мистицизм', 'Mystik', 'Mysticisme', 'Misticismo', 'Misticismo', 'Mistycyzm'],
    'Restoration': ['Восстановление', 'Wiederherstellung', 'Guérison', 'Restauración', 'Recupero', 'Przywrócenie'],
    'Acrobatics': ['Акробатика', 'Akrobatik', 'Acrobatie', 'Acrobacia', 'Acrobazia', 'Akrobatyka'],
    'Light Armor': ['Лёгкие доспехи', 'Leichte Rüstung', 'Armure légère', 'Armadura ligera', 'Armatura leggera', 'Lekki pancerz'],
    'Marksman': ['Стрельба', 'Schütze', 'Précision', 'Tirador', 'Mira', 'Strzelectwo'],
    'Mercantile': ['Торговля', 'Handelsgeschick', 'Marchandage', 'Mercantil', 'Commercio', 'Handel'],
    'Security': ['Взлом', 'Sicherheit', 'Sécurité', 'Seguridad', 'Sicurezza', 'Zabezpieczenia'],
    'Sneak': ['Скрытность', 'Schleichen', 'Discrétion', 'Sigilo', 'Furtività', 'Skradanie'],
    'Speechcraft': ['Красноречие', 'Wortgewandtheit', 'Éloquence', 'Elocuencia', 'Oratoria', 'Retoryka'],
    'Carried weight': ['Вес груза', 'Traglast', 'Charge portée', 'Peso llevado', 'Peso trasportato', 'Obciążenie'],
    'Compass unavailable': ['Компас недоступен', 'Kompass nicht verfügbar', 'Boussole indisponible', 'Brújula no disponible', 'Bussola non disponibile', 'Kompas niedostępny'],
    'Bearing': ['Азимут', 'Richtung', 'Cap', 'Rumbo', 'Direzione', 'Kierunek'],
    'Active benefits': ['Усиления', 'Aktive Boni', 'Bonus actifs', 'Mejoras activas', 'Benefici attivi', 'Aktywne premie'],
    'Player resources': ['Показатели персонажа', 'Spielerwerte', 'Ressources', 'Recursos', 'Risorse', 'Zasoby postaci'],
    'Equipped weapon and active spell': ['Оружие и заклинание', 'Waffe und Zauber', 'Arme et sort', 'Arma y hechizo', 'Arma e incantesimo', 'Broń i zaklęcie'],
    'Weapon charge': ['Заряд оружия', 'Waffenladung', 'Charge de l’arme', 'Carga del arma', 'Carica dell’arma', 'Ładunek broni'],
    'Character journal': ['Дневник персонажа', 'Tagebuch', 'Journal', 'Diario', 'Diario', 'Dziennik'],
    'Journal sections': ['Разделы дневника', 'Tagebuchbereiche', 'Sections du journal', 'Secciones', 'Sezioni', 'Działy'],
    'Section tabs': ['Вкладки раздела', 'Reiter', 'Onglets', 'Pestañas', 'Schede', 'Zakładki'],
    'Zoom out': ['Отдалить', 'Verkleinern', 'Zoom arrière', 'Alejar', 'Riduci', 'Oddal'],
    'Zoom in': ['Приблизить', 'Vergrößern', 'Zoom avant', 'Acercar', 'Ingrandisci', 'Przybliż'],
    'Selection details': ['Подробности', 'Details', 'Détails', 'Detalles', 'Dettagli', 'Szczegóły'],
    'Select': ["Выбрать", "Auswählen", "Choisir", "Elegir", "Seleziona", "Wybierz"],
    'Back': ["Назад", "Zurück", "Retour", "Atrás", "Indietro", "Wstecz"],
    'Vitals': ['Показатели', 'Vitalwerte', 'Vitalité', 'Vitalidad', 'Parametri', 'Parametry'],
    'Navigation': ['Навигация', 'Navigation', 'Navigation', 'Navegación', 'Navigazione', 'Nawigacja'],
    'HP': ['ОЗ', 'LP', 'PV', 'PS', 'PS', 'PŻ'],
    'MP': ['ОМ', 'MP', 'PM', 'PM', 'PM', 'PM'],
    'FP': ['ОВ', 'AP', 'PF', 'PF', 'PF', 'PK'],
    'Maximum': ['Максимум', 'Maximum', 'Maximum', 'Máximo', 'Massimo', 'Maksimum'],
    'Max': ['Макс.', 'Max.', 'Max.', 'Máx.', 'Max.', 'Maks.'],
    'Tablet': ["Табличка", "Tafel", "Tablette", "Tablilla", "Tavoletta", "Tablica"],
    'Chapter': ["Глава", "Kapitel", "Chapitre", "Capítulo", "Capitolo", "Rozdział"],
    'Expand map': ["Развернуть карту", "Karte vergrößern", "Agrandir la carte", "Ampliar mapa", "Espandi mappa", "Powiększ mapę"],
    'Restore map': ["Свернуть карту", "Karte verkleinern", "Réduire la carte", "Reducir mapa", "Riduci mappa", "Zmniejsz mapę"],
  };
  let column = -1;
  const text = key => Object.prototype.hasOwnProperty.call(labels, key) ? labels[key][column] || key : key;

  // Translate only well-defined launcher-generated fields. Spell effects,
  // book excerpts and plugin descriptions remain in their source language.
  window.duoItemDetail = line => {
    const stats = line.match(/^Attack speed: ([-+.\deE]+); Reach: ([-+.\deE]+)$/);
    if (stats) return text('Attack speed') + ' ' + stats[1] + ' · ' + text('Reach') + ' ' + stats[2];
    for (const prefix of ['Equipment slot', 'Soul capacity']) {
      if (line.startsWith(prefix + ': ')) {
        const parts = line.slice(prefix.length + 2).split(', ').map(text);
        return text(prefix) + ' · ' + parts.join(', ');
      }
    }
    return line === 'Ignores normal weapon resistance' ? text(line) : line;
  };
  window.duoStat = name => name.endsWith(':') ? text(name.slice(0, -1)) + ':' : text(name);
  window.duoText = text;
  window.setDuoLanguage = language => {
    column = languages.indexOf(language);
    document.documentElement.lang = column < 0 ? 'en' : language;
    for (const element of document.querySelectorAll('[data-caption]')) {
      const label = text(element.dataset.caption);
      // Resource counters are separate output nodes updated by the HUD.
      element.firstChild.nodeValue = label + (element.childElementCount ? ' ' : '');
    }
    for (const element of document.querySelectorAll('[data-aria]')) {
      if (element.dataset?.aria) element.setAttribute('aria-label', text(element.dataset.aria));
    }
    const directions = {
      ru: 'С СВ В ЮВ Ю ЮЗ З СЗ', de: 'N NO O SO S SW W NW', fr: 'N NE E SE S SO O NO',
      es: 'N NE E SE S SO O NO', it: 'N NE E SE S SO O NO',
      pl: 'N NE E SE S SW W NW',
    };
    const compass = (directions[language] || 'N NE E SE S SW W NW').split(' ');
    document.querySelectorAll('#compass-ticks span:not(.minor)').forEach((tick, i) => tick.textContent = compass[i]);
  };
})();
