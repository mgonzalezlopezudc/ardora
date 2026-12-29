(() => {
  "use strict";

  const VALID_STYLES = ["atlas", "observatory", "telemetry", "pelagic"];
  const STORAGE_STYLE = "ardora-style";
  const STORAGE_SIDEBAR = "ardora-sidebar";
  const STORAGE_SIDEBAR_WIDTH = "ardora-sidebar-width";
  const SIDEBAR_MIN = 200;
  const SIDEBAR_MAX = 460;
  const SIDEBAR_DEFAULT = 300;
  const MOBILE_QUERY = "(max-width: 67em)";

  function isEditableTarget(el) {
    if (!el) return false;
    const tag = el.tagName;
    return tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT" || el.isContentEditable;
  }

  function applyStyle(styleId, persist) {
    const chosen = VALID_STYLES.includes(styleId) ? styleId : "atlas";
    document.body.dataset.style = chosen;
    if (persist) {
      try { localStorage.setItem(STORAGE_STYLE, chosen); } catch (e) {}
    }
    document.querySelectorAll(".ardora-style-option").forEach((btn) => {
      btn.setAttribute("aria-checked", String(btn.dataset.styleValue === chosen));
    });
  }

  function initThemeMenu() {
    const toggleBtn = document.getElementById("ardora-style-toggle");
    const menu = document.getElementById("ardora-style-menu");
    if (!toggleBtn || !menu) return;

    const current = document.body.dataset.style || "atlas";
    applyStyle(current, false);

    function openMenu() {
      menu.hidden = false;
      toggleBtn.setAttribute("aria-expanded", "true");
    }

    function closeMenu() {
      menu.hidden = true;
      toggleBtn.setAttribute("aria-expanded", "false");
    }

    toggleBtn.addEventListener("click", (ev) => {
      ev.stopPropagation();
      if (menu.hidden) openMenu();
      else closeMenu();
    });

    menu.querySelectorAll(".ardora-style-option").forEach((btn) => {
      btn.addEventListener("click", () => {
        applyStyle(btn.dataset.styleValue, true);
        closeMenu();
        toggleBtn.focus();
      });
    });

    document.addEventListener("click", (ev) => {
      if (!menu.hidden && !menu.contains(ev.target) && ev.target !== toggleBtn) {
        closeMenu();
      }
    });

    document.addEventListener("keydown", (ev) => {
      if (ev.key === "Escape" && !menu.hidden) {
        closeMenu();
        toggleBtn.focus();
      }
    });
  }

  function initSidebarToggle() {
    const btn = document.getElementById("ardora-sidebar-toggle");
    const navCheckbox = document.getElementById("__navigation");
    if (!btn) return;

    function toggleSidebar() {
      if (window.matchMedia(MOBILE_QUERY).matches) {
        if (navCheckbox) navCheckbox.checked = !navCheckbox.checked;
      } else {
        const hidden = document.documentElement.classList.toggle("ardora-sidebar-hidden");
        try { localStorage.setItem(STORAGE_SIDEBAR, hidden ? "hidden" : "visible"); } catch (e) {}
      }
    }

    btn.addEventListener("click", toggleSidebar);

    document.addEventListener("keydown", (ev) => {
      if (ev.metaKey || ev.ctrlKey || ev.altKey || isEditableTarget(ev.target)) return;
      if (ev.key === "t" || ev.key === "T") {
        ev.preventDefault();
        toggleSidebar();
      }
    });
  }

  function initSidebarResizer() {
    const handle = document.getElementById("ardora-sidebar-resizer");
    const sidebar = document.querySelector(".sidebar-drawer");
    if (!handle || !sidebar) return;

    function maxAllowed() {
      return Math.max(SIDEBAR_MIN, Math.min(SIDEBAR_MAX, Math.floor(window.innerWidth * 0.45)));
    }

    function applyWidth(px, persist) {
      const clamped = Math.round(Math.max(SIDEBAR_MIN, Math.min(maxAllowed(), px)));
      document.documentElement.style.setProperty("--ardora-sidebar-width", clamped + "px");
      handle.setAttribute("aria-valuenow", String(clamped));
      if (persist) {
        try { localStorage.setItem(STORAGE_SIDEBAR_WIDTH, String(clamped)); } catch (e) {}
      }
    }

    function resetWidth() {
      document.documentElement.style.removeProperty("--ardora-sidebar-width");
      handle.setAttribute("aria-valuenow", String(SIDEBAR_DEFAULT));
      try { localStorage.removeItem(STORAGE_SIDEBAR_WIDTH); } catch (e) {}
    }

    let dragging = false;

    handle.addEventListener("pointerdown", (ev) => {
      if (ev.button !== 0 || window.matchMedia(MOBILE_QUERY).matches) return;
      ev.preventDefault();
      dragging = true;
      handle.setPointerCapture(ev.pointerId);
      document.documentElement.classList.add("ardora-sidebar-resizing");
    });

    handle.addEventListener("pointermove", (ev) => {
      if (!dragging) return;
      applyWidth(ev.clientX, false);
    });

    function stopDrag(ev) {
      if (!dragging) return;
      dragging = false;
      document.documentElement.classList.remove("ardora-sidebar-resizing");
      if (handle.hasPointerCapture(ev.pointerId)) {
        handle.releasePointerCapture(ev.pointerId);
      }
      applyWidth(sidebar.getBoundingClientRect().width, true);
    }

    handle.addEventListener("pointerup", stopDrag);
    handle.addEventListener("pointercancel", stopDrag);
    handle.addEventListener("dblclick", resetWidth);

    handle.addEventListener("keydown", (ev) => {
      if (window.matchMedia(MOBILE_QUERY).matches) return;
      const step = ev.shiftKey ? 40 : 16;
      const current = sidebar.getBoundingClientRect().width;
      if (ev.key === "ArrowLeft") {
        ev.preventDefault();
        applyWidth(current - step, true);
      } else if (ev.key === "ArrowRight") {
        ev.preventDefault();
        applyWidth(current + step, true);
      } else if (ev.key === "Home") {
        ev.preventDefault();
        resetWidth();
      }
    });

    // Keep persisted width synced with aria-valuenow on load
    try {
      const initial = parseInt(localStorage.getItem(STORAGE_SIDEBAR_WIDTH), 10);
      if (initial >= SIDEBAR_MIN && initial <= SIDEBAR_MAX) {
        handle.setAttribute("aria-valuenow", String(initial));
      }
    } catch (e) {}
  }

  function initSearchBar() {
    const toggleBtn = document.getElementById("ardora-search-toggle");
    const bar = document.getElementById("ardora-searchbar");
    const input = document.getElementById("ardora-search-input");
    const closeBtn = document.getElementById("ardora-search-close");
    if (!toggleBtn || !bar || !input) return;

    function openSearch() {
      bar.hidden = false;
      toggleBtn.setAttribute("aria-expanded", "true");
      input.focus();
      input.select();
    }

    function closeSearch() {
      bar.hidden = true;
      toggleBtn.setAttribute("aria-expanded", "false");
    }

    toggleBtn.addEventListener("click", () => {
      if (bar.hidden) openSearch();
      else closeSearch();
    });

    if (closeBtn) {
      closeBtn.addEventListener("click", () => {
        closeSearch();
        toggleBtn.focus();
      });
    }

    // Auto-open and prefill search bar on search.html when a query is present
    const params = new URLSearchParams(window.location.search);
    const q = params.get("q");
    if (q !== null && document.getElementById("search-results")) {
      input.value = q;
      bar.hidden = false;
      toggleBtn.setAttribute("aria-expanded", "true");
    }

    document.addEventListener("keydown", (ev) => {
      if (ev.key === "Escape" && !bar.hidden) {
        closeSearch();
        toggleBtn.focus();
        return;
      }
      if (ev.metaKey || ev.ctrlKey || ev.altKey || isEditableTarget(ev.target)) return;
      if (ev.key === "/" || ev.key === "s" || ev.key === "S") {
        ev.preventDefault();
        openSearch();
      }
    });
  }

  function initFigureViewer() {
    if (!window.HTMLDialogElement) return;
    const links = document.querySelectorAll('article[role="main"] a.image-reference');
    if (!links.length) return;

    const viewer = document.createElement("dialog");
    viewer.className = "ardora-viewer";
    viewer.setAttribute("aria-label", "Figure viewer");
    viewer.innerHTML = `
      <div class="viewer-tools">
        <button type="button" aria-label="Zoom out">−</button>
        <button type="button" aria-label="Zoom in">+</button>
        <button type="button">Fit</button>
        <a>Original</a>
        <button type="button" autofocus>Close</button>
      </div>
      <div class="viewer-area" tabindex="0" role="region" aria-label="Scrollable figure">
        <img alt="">
      </div>
      <div class="viewer-caption"></div>`;
    document.body.append(viewer);

    const [minus, plus, fit, close] = viewer.querySelectorAll("button");
    const area = viewer.querySelector(".viewer-area");
    const picture = area.querySelector("img");
    const caption = viewer.querySelector(".viewer-caption");
    let activeMedia = picture;
    let activeRatio = 1;
    let scale = 1;

    function zoom(next, focus) {
      // Keep the same point in view as the image grows past the viewport.
      const x = focus?.x ?? (area.scrollLeft + area.clientWidth / 2) / area.scrollWidth;
      const y = focus?.y ?? (area.scrollTop + area.clientHeight / 2) / area.scrollHeight;
      scale = Math.min(8, Math.max(1, next));
      const ratio = activeMedia === picture
        ? (picture.naturalWidth / picture.naturalHeight)
        : activeRatio;
      if (Number.isFinite(ratio) && ratio > 0) {
        activeMedia.style.width = Math.min(area.clientWidth, area.clientHeight * ratio) * scale + "px";
      }
      area.scrollLeft = x * area.scrollWidth - area.clientWidth / 2;
      area.scrollTop = y * area.scrollHeight - area.clientHeight / 2;
      const focused = document.activeElement;
      minus.disabled = fit.disabled = scale === 1;
      plus.disabled = scale === 8;
      // Disabling Fit or a zoom button can drop keyboard focus outside the dialog.
      if (viewer.contains(focused) && focused.disabled) area.focus({ preventScroll: true });
    }

    plus.onclick = () => zoom(scale * 2);
    minus.onclick = () => zoom(scale / 2);
    fit.onclick = () => zoom(1);
    close.onclick = () => viewer.close();
    viewer.addEventListener("keydown", (event) => {
      event.stopPropagation();
      if (event.ctrlKey || event.metaKey || event.altKey) return;
      if (event.key === "+" || event.key === "=") plus.click();
      if (event.key === "-") minus.click();
      if (event.key === "0") fit.click();
    });
    window.addEventListener("resize", () => {
      if (viewer.open) zoom(scale);
    });

    for (const link of links) {
      const image = link.querySelector("img");
      const svg = image ? null : link.querySelector("svg.ardora-inline-svg");
      const media = image || svg;
      if (!media || link.hasAttribute("download")) continue;
      // Keep links to other pages and downloads working as authored.
      if (image && link.href !== image.src) continue;
      if (svg && link.getAttribute("href") !== svg.dataset.src) continue;
      link.setAttribute("aria-haspopup", "dialog");
      link.title = "Enlarge figure";
      link.addEventListener("click", (event) => {
        if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
        event.preventDefault();
        const text = media.closest("figure")?.querySelector(".caption-text");
        caption.textContent = text?.textContent.trim() || "";
        viewer.querySelector("a").href = link.href;
        // On a phone, fitting a wide diagram barely enlarges it. Start at
        // the tapped detail and keep Fit available for the whole diagram.
        const detail = media.closest("figure") && window.matchMedia("(max-width: 40em)").matches;
        const rect = media.getBoundingClientRect();
        const focus = event.detail > 0 && rect.width > 0 && rect.height > 0
          ? { x: (event.clientX - rect.left) / rect.width, y: (event.clientY - rect.top) / rect.height }
          : { x: 0.5, y: 0.5 };
        area.querySelectorAll("svg.ardora-inline-svg").forEach((el) => el.remove());
        if (image) {
          picture.hidden = false;
          activeMedia = picture;
          picture.alt = image.alt;
          picture.onload = () => zoom(detail ? 2 : 1, focus);
          picture.src = image.src;
          viewer.showModal();
        } else {
          picture.hidden = true;
          const clone = svg.cloneNode(true);
          clone.removeAttribute("id");
          clone.querySelectorAll("[id]").forEach((el) => el.removeAttribute("id"));
          const vb = svg.viewBox?.baseVal;
          activeRatio = vb && vb.width > 0 && vb.height > 0
            ? vb.width / vb.height
            : (rect.width / Math.max(rect.height, 1));
          activeMedia = clone;
          area.append(clone);
          viewer.showModal();
          zoom(detail ? 2 : 1, focus);
        }
        caption.scrollTop = 0;
      });
    }
  }

  function initDrawersAndPrint() {
    const printBtn = document.getElementById("ardora-print-btn");
    if (printBtn) {
      printBtn.addEventListener("click", () => window.print());
    }

    const tocCheckbox = document.getElementById("__toc");
    const navCheckbox = document.getElementById("__navigation");

    // Close the slide-over TOC drawer after jumping to a section
    document.querySelectorAll(".toc-drawer a").forEach((link) => {
      link.addEventListener("click", () => {
        if (tocCheckbox) tocCheckbox.checked = false;
      });
    });

    document.addEventListener("keydown", (ev) => {
      if (ev.key === "Escape") {
        if (tocCheckbox && tocCheckbox.checked) tocCheckbox.checked = false;
        if (navCheckbox && navCheckbox.checked) navCheckbox.checked = false;
      }
    });
  }

  document.addEventListener("DOMContentLoaded", () => {
    initThemeMenu();
    initSidebarToggle();
    initSidebarResizer();
    initSearchBar();
    initDrawersAndPrint();
    initFigureViewer();
  });
})();
