'use strict';

// Data-table columns, row rendering and selected-item details.
window.createDuoJournalRows = ({ button, texture, cleanText, send }) => {
  const t = window.duoText || (key => key);
  const inventoryColumns = [['armor', 'Armor'], ['damage', 'Damage'], ['weight', 'Weight'], ['value', 'Value']];
  const magicColumns = [['power', 'Power'], ['duration', 'Time', 'Duration'], ['magicka', 'Cost', 'Magicka cost']];
  const list = document.getElementById('journal-list');
  const columnHeader = document.getElementById('journal-columns');
  const rows = document.getElementById('journal-rows');
  const detail = document.getElementById('journal-detail');
  let state = {};
  let rowFingerprint = '', detailFingerprint = '';
  const HOLD_MS = 500, MOVE_LIMIT = 12;

  function rowName(entry) {
    const name = cleanText(entry.name);
    return state.section === 0 && state.page <= 3 ? window.duoStat(name) : name;
  }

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

  function rowButton(index) {
    const line = document.createElement('button');
    line.type = 'button';
    line.disabled = !!state.modal;
    let timer, pointer, startX, startY, suppressClick = false;
    function cancel() {
      clearTimeout(timer);
      timer = undefined;
      pointer = undefined;
    }
    line.addEventListener('pointerdown', event => {
      if (event.button !== 0 || state.modal) return;
      cancel();
      suppressClick = false;
      pointer = event.pointerId;
      startX = event.clientX;
      startY = event.clientY;
      const generation = state.generation;
      if (state.section !== 0) timer = setTimeout(() => {
        if (pointer === undefined || !line.isConnected || state.modal || state.generation !== generation) return;
        suppressClick = true;
        send(4, index, event);
      }, HOLD_MS);
    });
    line.addEventListener('pointermove', event => {
      if (event.pointerId === pointer && Math.hypot(event.clientX - startX, event.clientY - startY) > MOVE_LIMIT) {
        suppressClick = true;
        cancel();
      }
    });
    line.addEventListener('pointerup', cancel);
    line.addEventListener('pointercancel', () => { suppressClick = true; cancel(); });
    line.addEventListener('pointerleave', cancel);
    line.addEventListener('contextmenu', event => event.preventDefault());
    line.addEventListener('click', event => {
      cancel();
      if (suppressClick) { suppressClick = false; return; }
      send(state.loot ? 4 : 3, index, event);
    });
    return line;
  }

  function renderRows() {
    const data = state.rows || [];
    const key = JSON.stringify([state.section, state.page, data, !!state.loot, !!state.modal, !!state.truncated]);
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
          heading.textContent = t(caption);
          if (fullName) heading.title = t(fullName);
          columnHeader.append(heading);
        }
      }
      rows.replaceChildren();
      if (!data.length) {
        const empty = document.createElement('p');
        empty.className = 'journal-empty';
        empty.textContent = t('No entries');
        rows.append(empty);
      }
      data.forEach((value, index) => {
        const line = rowButton(index);
        line.className = columns.length ? 'journal-row journal-row-columns' : 'journal-row';
        if (state.section === 1) line.classList.add('journal-item');
        if (value.equipped) line.classList.add('equipped');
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
          const icon = document.createElement('span');
          icon.className = 'journal-item-icon';
          icon.append(image);
          if (value.stolen) {
            if (value.statusIcon) {
              const stolen = new Image();
              stolen.className = 'journal-stolen-icon';
              stolen.alt = t('Stolen');
              stolen.src = texture(value.statusIcon);
              stolen.onerror = () => { stolen.hidden = true; };
              icon.append(stolen);
            }
          }
          if (state.section === 3) line.append(icon);
          else title.append(icon);
        }
        const label = document.createElement('span');
        label.textContent = rowName(value);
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
          status.textContent = t('Equipped');
          label.append(status);
        }
        if (value.stolen) {
          const status = document.createElement('small');
          status.className = 'journal-stolen';
          status.textContent = t('Stolen');
          label.append(status);
        }
        if (value.charge?.max > 0) {
          const points = document.createElement('small');
          points.className = 'journal-charge';
          points.textContent = t('Charge') + ' ' + Math.round(value.charge.current) + ' / ' + value.charge.max;
          points.style.setProperty('--item-charge-fill', Math.max(0, Math.min(100, 100 * value.charge.current / value.charge.max)) + '%');
          label.append(points);
        }
        title.append(label);
        line.append(title);
        if (columns.length) {
          const accessible = [cleanText(value.name), count ? `${t('Quantity')} ${count}` : '', value.equipped ? t('Equipped') : ''];
          for (const [field, caption, fullName] of columns) {
            const cell = document.createElement('small');
            cell.textContent = t(cleanText(value[field])) || '-';
            cell.dataset.metric = t(caption);
            line.append(cell);
            accessible.push(`${t(fullName || caption)} ${cell.textContent}`);
          }
          line.setAttribute('aria-label', accessible.filter(Boolean).join(', '));
        } else if (state.section === 3) {
          // A quest entry is prose. Keep its title and date above the text,
          // even when the detail pane narrows the available column.
          line.classList.add('journal-quest');
          if (value.tracked) {
            const active = document.createElement('small');
            active.className = 'journal-tracked';
            active.textContent = t('Active Quest');
            title.append(active);
          }
          let text = cleanText(value.detail);
          const stamp = cleanText(value.questDate);
          if (stamp) {
            const date = document.createElement('small');
            date.textContent = stamp;
            title.append(date);
            if (text.startsWith(stamp)) text = text.slice(stamp.length).trim();
          }
          const description = document.createElement('span');
          description.className = 'journal-quest-text';
          description.textContent = text;
          if (description.textContent) line.append(description);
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
        warning.textContent = t('List limit reached. Choose a narrower category.');
        rows.append(warning);
      }
    }
    const selected = rows.children[state.inspected];
    const focused = rows.children[state.focus];
    for (const row of rows.children) {
      row.classList.toggle('focused', row === focused);
      row.classList.toggle('inspected', row === selected);
      if (row.classList.contains('equipped')) row.setAttribute('aria-current', 'true');
      else row.removeAttribute('aria-current');
    }
    if (focused && state.focus !== state.previousFocus) focused.scrollIntoView({ block: 'nearest' });
  }

  function renderDetail() {
    const index = state.inspected ?? -1;
    const entry = state.rows[index];
    const fingerprint = JSON.stringify([state.generation, state.section, index, entry, state.detail, !!state.modal]);
    if (fingerprint === detailFingerprint && detail.hidden === !entry) return;
    detailFingerprint = fingerprint;
    detail.hidden = !entry;
    detail.replaceChildren();
    if (!entry) return;

    const toolbar = document.createElement('div');
    toolbar.className = 'journal-detail-toolbar';
    if (state.section === 1 && entry.action) {
      const drop = button(t('Drop item'), 8, index, false);
      drop.className = 'journal-drop';
      toolbar.append(drop);
    }
    const close = button('×', 4, -1, false);
    close.className = 'journal-detail-close';
    close.setAttribute('aria-label', t('Close details'));
    toolbar.append(close);
    detail.append(toolbar);

    const heading = document.createElement('div');
    heading.className = 'journal-detail-heading';
    if (entry.icon) {
      const icon = new Image();
      icon.alt = '';
      icon.src = texture(entry.icon);
      icon.onerror = () => { icon.hidden = true; };
      heading.append(icon);
    }
    const caption = document.createElement('div');
    const title = document.createElement('strong');
    title.textContent = rowName(entry);
    caption.append(title);
    if (entry.kind) {
      const kind = document.createElement('small');
      kind.textContent = t(cleanText(entry.kind));
      caption.append(kind);
    }
    heading.append(caption);
    detail.append(heading);

    const metrics = document.createElement('dl');
    metrics.className = 'journal-detail-metrics';
    const fields = state.section === 1
      ? [...inventoryColumns, ['condition', 'Condition'], ['count', 'Quantity']]
      : state.section === 2 ? magicColumns : [];
    for (const [field, label, fullName] of fields) {
      const value = cleanText(entry[field]);
      if (!value || value === '-') continue;
      const dt = document.createElement('dt'), dd = document.createElement('dd');
      dt.textContent = t(fullName || label);
      dd.textContent = t(value);
      metrics.append(dt, dd);
    }
    if (entry.charge?.max > 0) {
      const dt = document.createElement('dt'), dd = document.createElement('dd');
      dt.textContent = t('Charge');
      dd.textContent = Math.round(entry.charge.current) + ' / ' + entry.charge.max;
      dd.className = 'journal-charge';
      metrics.append(dt, dd);
    }
    if (metrics.children.length) detail.append(metrics);
    if (entry.equipped || entry.stolen) {
      const status = document.createElement('p');
      status.className = 'journal-detail-status';
      status.textContent = [entry.equipped ? t('Equipped') : '', entry.stolen ? t('Stolen') : ''].filter(Boolean).join(' · ');
      detail.append(status);
    }
    const description = (cleanText(state.detail) || (state.section === 3 ? cleanText(entry.detail) : ''))
      .split('\n').filter(line => line.trim() !== cleanText(entry.kind)).join('\n').trim();
    if (description) {
      const body = document.createElement('p');
      body.className = 'journal-detail-description';
      body.textContent = state.section === 1 ? description.split('\n').map(window.duoItemDetail).join('\n') : description;
      detail.append(body);
    }
  }

  return {
    reset() { rowFingerprint = detailFingerprint = ''; },
    resetScroll() { rows.scrollTop = 0; },
    hideDetail() { detail.hidden = true; detailFingerprint = ''; },
    render(next, previousFocus) {
      state = { ...next, previousFocus };
      renderRows();
      renderDetail();
    }
  };
};
