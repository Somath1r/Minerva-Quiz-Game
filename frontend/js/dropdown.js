(function () {
  function enhance(select) {
    if (!select || select.dataset.enhanced) return;
    select.dataset.enhanced = '1';

    const wrap = document.createElement('div');
    wrap.className = 'px-dd';
    select.parentNode.insertBefore(wrap, select);
    wrap.appendChild(select);
    select.classList.add('px-dd-native');
    select.tabIndex = -1;
    select.setAttribute('aria-hidden', 'true');

    const trigger = document.createElement('button');
    trigger.type = 'button';
    trigger.className = 'px-dd-trigger';
    trigger.setAttribute('aria-haspopup', 'listbox');
    trigger.setAttribute('aria-expanded', 'false');
    trigger.innerHTML = '<span class="px-dd-label"></span><span class="px-dd-arrow" aria-hidden="true">▼</span>';

    const menu = document.createElement('ul');
    menu.className = 'px-dd-menu';
    menu.setAttribute('role', 'listbox');
    menu.hidden = true;

    wrap.append(trigger, menu);
    const labelEl = trigger.querySelector('.px-dd-label');
    let active = 0;

    const items = () => [...menu.querySelectorAll('.px-dd-item')];

    function syncLabel() {
      const opt = select.options[select.selectedIndex];
      labelEl.textContent = opt ? opt.textContent : '— Pilih —';
      labelEl.classList.toggle('is-placeholder', !opt || !opt.value);
      trigger.disabled = select.disabled;
      items().forEach(li => {
        const sel = li.dataset.value === select.value;
        li.classList.toggle('is-selected', sel);
        li.setAttribute('aria-selected', sel ? 'true' : 'false');
      });
    }

    function build() {
      menu.innerHTML = '';
      [...select.options].forEach(opt => {
        if (!opt.value) return;               // lewati opsi placeholder kosong
        const li = document.createElement('li');
        li.className = 'px-dd-item';
        li.setAttribute('role', 'option');
        li.dataset.value = opt.value;
        li.textContent = opt.textContent;
        menu.appendChild(li);
      });
      syncLabel();
    }

    function highlight() {
      const list = items();
      list.forEach((li, i) => li.classList.toggle('is-active', i === active));
      if (list[active]) list[active].scrollIntoView({ block: 'nearest' });
    }

    function open() {
      if (trigger.disabled) return;
      syncLabel();
      menu.hidden = false;
      wrap.classList.add('is-open');
      trigger.setAttribute('aria-expanded', 'true');
      active = Math.max(0, items().findIndex(li => li.classList.contains('is-selected')));
      highlight();
    }
    function close() {
      menu.hidden = true;
      wrap.classList.remove('is-open');
      trigger.setAttribute('aria-expanded', 'false');
    }
    function choose(li) {
      select.value = li.dataset.value;
      select.dispatchEvent(new Event('change', { bubbles: true }));   // beri tahu kode lama
      syncLabel();
      close();
      trigger.focus();
    }

    trigger.addEventListener('click', () => (menu.hidden ? open() : close()));
    menu.addEventListener('click', e => {
      const li = e.target.closest('.px-dd-item');
      if (li) choose(li);
    });
    menu.addEventListener('mouseover', e => {
      const li = e.target.closest('.px-dd-item');
      if (li) { active = items().indexOf(li); highlight(); }
    });
    document.addEventListener('click', e => { if (!wrap.contains(e.target)) close(); });

    wrap.addEventListener('keydown', e => {
      const list = items();
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
        e.preventDefault();
        if (menu.hidden) return open();
        active = (active + (e.key === 'ArrowDown' ? 1 : -1) + list.length) % list.length;
        highlight();
      } else if (e.key === 'Enter' && !menu.hidden) {
        e.preventDefault();
        if (list[active]) choose(list[active]);
      } else if (e.key === 'Escape' || e.key === 'Tab') {
        close();
      }
    });

    // isi pilihan kuis diisi belakangan oleh app.js -> bangun ulang otomatis
    new MutationObserver(build).observe(select, {
      childList: true, subtree: true, attributes: true, attributeFilter: ['disabled']
    });
    select.addEventListener('change', syncLabel);

    build();
  }

  function init() { enhance(document.getElementById('quizSelect')); }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
  else init();
})();