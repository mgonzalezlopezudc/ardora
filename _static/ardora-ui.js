(() => {
  "use strict";

  const VALID_STYLES = ["atlas", "observatory", "telemetry", "pelagic"];
  const STORAGE_STYLE = "ardora-style";
  const STORAGE_SIDEBAR = "ardora-sidebar";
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
    initSearchBar();
    initDrawersAndPrint();
  });
})();
