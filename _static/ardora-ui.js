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
      if (ev && handle.hasPointerCapture(ev.pointerId)) {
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

    function openSearch(selectText) {
      bar.hidden = false;
      toggleBtn.setAttribute("aria-expanded", "true");
      input.focus();
      if (selectText) input.select();
    }

    function closeSearch() {
      bar.hidden = true;
      toggleBtn.setAttribute("aria-expanded", "false");
    }

    toggleBtn.addEventListener("click", () => {
      if (bar.hidden) openSearch(true);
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
        openSearch(true);
      }
    });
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
  });
})();
