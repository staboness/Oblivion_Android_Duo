'use strict';

// Data-table columns, row rendering and selected-item details.
window.createDuoJournalRows = ({ button, texture, cleanText }) => {
  const inventoryColumns = [['armor', 'Armor'], ['damage', 'Damage'], ['weight', 'Weight'], ['value', 'Value']];
  const magicColumns = [['power', 'Power'], ['duration', 'Time', 'Duration'], ['magicka', 'Cost', 'Magicka cost']];
  const list = document.getElementById('journal-list');
  const columnHeader = document.getElementById('journal-columns');
  const rows = document.getElementById('journal-rows');
  const detail = document.getElementById('journal-detail');
  let state = {};
  let rowFingerprint = '';

  function columnsForPage() {
    if (state.section === 1) {
      const { page } = state;
      return inventoryColumns.filter(([key]) => {
        if (key === 'armor') return page === 1 || page === 3;
        if (key === 'damage') return page === 1 || page === 2;
        return true;
      });
    }
    if (state.section === 2) return state.page === 5 ? magicColumns.slice(0, 2) : magicColumns;
    return [];
  }

  function renderRows() {
    const data = state.rows || [];
    const key = JSON.stringify([state.section, state.page, data, !!state.modal, !!state.truncated]);
    if (key !== rowFingerprint) {
      rowFingerprint = key;
      const columns = columnsForPage();
      list.style.setProperty('--journal-column-count', columns.length);
      columnHeader.hidden = !columns.length || !data.length;
      columnHeader.replaceChildren();
      if (!columnHeader.hidden) {
        const name = state.section === 1 ? 'Item' : state.page === 5 ? 'Effect' : 'Spell';
        const captions = [['name', name], ...columns];
        for (const [, caption, fullName] of captions) {
          const heading = document.createElement('span');
          heading.textContent = caption;
          if (fullName) heading.title = fullName;
          columnHeader.append(heading);
        }
      }
      rows.replaceChildren();
      if (!data.length) {
        const empty = document.createElement('p');
        empty.className = 'journal-empty';
        empty.textContent = 'No entries';
        rows.append(empty);
      }
      data.forEach((value, index) => {
        const line = button('', 3, index, false);
        line.className = columns.length ? 'journal-row journal-row-columns' : 'journal-row';
        const title = document.createElement('span');
        title.className = 'journal-row-title';
        if (value.icon) {
          const image = new Image();
          image.alt = '';
          // Start the first screen immediately, even before the list is laid out.
          if (index < 10) {
            image.fetchPriority = 'high';
            image.decoding = 'sync';
          } else {
            image.loading = 'lazy';
          }
          image.src = texture(value.icon);
          image.onerror = () => { image.hidden = true; };
          title.append(image);
        }
        const label = document.createElement('span');
        label.textContent = cleanText(value.name);
        const count = cleanText(value.count);
        if (count) {
          const quantity = document.createElement('small');
          quantity.className = 'journal-item-count';
          quantity.textContent = '×' + count;
          label.append(quantity);
        }
        if (value.equipped) {
          const status = document.createElement('small');
          status.className = 'journal-equipped';
          status.textContent = 'Equipped';
          label.append(status);
        }
        if (value.charge?.max > 0) {
          const points = document.createElement('small');
          points.className = 'journal-charge';
          points.textContent = 'Charge ' + Math.round(value.charge.current) + ' / ' + value.charge.max;
          label.append(points);
        }
        title.append(label);
        line.append(title);
        if (columns.length) {
          const accessible = [cleanText(value.name), count ? `Quantity ${count}` : '', value.equipped ? 'Equipped' : ''];
          for (const [field, caption, fullName] of columns) {
            const cell = document.createElement('small');
            cell.textContent = cleanText(value[field]) || '-';
            line.append(cell);
            accessible.push(`${fullName || caption} ${cell.textContent}`);
          }
          line.setAttribute('aria-label', accessible.filter(Boolean).join(', '));
        } else {
          const info = document.createElement('small');
          const summary = cleanText(value.detail).split('\n').slice(0, 3).join('\n');
          info.textContent = summary || (state.section === 0 ? '-' : '');
          if (info.textContent) line.append(info);
        }
        rows.append(line);
      });
      if (state.truncated) {
        const warning = document.createElement('p');
        warning.className = 'journal-empty';
        warning.textContent = 'List limit reached. Choose a narrower category.';
        rows.append(warning);
      }
    }
    const selected = rows.children[state.selected];
    const focused = rows.children[state.focus];
    for (const row of rows.children) {
      row.classList.toggle('focused', row === focused);
      if (row === selected) row.setAttribute('aria-current', 'true');
      else row.removeAttribute('aria-current');
    }
    if (focused && state.focus !== state.previousFocus) focused.scrollIntoView({ block: 'nearest' });
  }

  function renderDetail() {
    const entry = state.rows[state.selected];
    const condition = cleanText(entry?.condition);
    let summary = entry?.detail;
    if (state.section === 1) summary = condition && condition !== '-' ? 'Condition ' + condition : '';
    if (state.section === 2) summary = '';
    const description = entry && [summary, state.detail].map(cleanText).filter(Boolean).join('\n');
    detail.hidden = !entry || (!description && state.section === 1);
    detail.replaceChildren();
    if (detail.hidden) return;
    const title = document.createElement('strong');
    title.textContent = cleanText(entry.name);
    const body = document.createElement('p');
    body.textContent = description || '-';
    detail.append(title, body);
  }

  return {
    reset() { rowFingerprint = ''; },
    resetScroll() { rows.scrollTop = 0; },
    hideDetail() { detail.hidden = true; },
    render(next, previousFocus) {
      state = { ...next, previousFocus };
      renderRows();
      renderDetail();
    }
  };
};
