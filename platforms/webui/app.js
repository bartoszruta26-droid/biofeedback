(() => {
  let patientEditSession = null;
  const pages = Array.from(document.querySelectorAll(".page"));
  const navItems = Array.from(document.querySelectorAll("[data-page]"));
  const breadcrumb = document.getElementById("breadcrumb");
  const sidebar = document.getElementById("sidebar");
  const mobileMenu = document.getElementById("mobileMenu");
  const quickModules = document.getElementById("quickModules");
  // Match the narrow layout in styles.css; a desktop sidebar is not an open overlay.
  const compactLayout = window.matchMedia?.("(max-width: 700px)");

  function setMobileMenuOpen(open) {
    sidebar.classList.toggle("open", open);
    mobileMenu.setAttribute("aria-expanded", String(open));
  }
  const apiStatus = document.getElementById("apiStatus");
  const pageNames = {
    dashboard: "Pulpit", measurements: "Pomiary", patients: "Pacjenci",
    training: "Trening", devices: "Urządzenia", diagnostics: "Diagnostyka",
    settings: "Ustawienia"
  };

  function isKnownPage(name) {
    return Object.prototype.hasOwnProperty.call(pageNames, name);
  }

  function updatePageLabel(name) {
    const title = pageNames[name];
    if (breadcrumb.textContent !== title) breadcrumb.textContent = title;
    const windowTitle = title + " | Biofeedback";
    if (document.title !== windowTitle) document.title = windowTitle;
  }

  function openPage(name, { focusDestination = false } = {}) {
    if (!isKnownPage(name)) return;
    if (name !== "patients") finishPatientEditor();
    const focused = document.activeElement;
    const hidesFocusedPage = pages.some((page) =>
      page.id !== "page-" + name && page.classList.contains("active") &&
      focused && page.contains(focused)
    );
    pages.forEach((page) => page.classList.toggle("active", page.id === "page-" + name));
    navItems.forEach((item) => {
      const active = item.dataset.page === name;
      item.classList.toggle("active", active);
      const current = item.getAttribute("aria-current");
      if (active && current !== "page") item.setAttribute("aria-current", "page");
      else if (!active && (current ?? null) !== null) item.removeAttribute("aria-current");
    });
    updatePageLabel(name);
    // A queued viewport event may leave the mobile open flag set on desktop.
    const closesCompactOverlay = sidebar.classList.contains("open") && compactLayout?.matches !== false;
    setMobileMenuOpen(false);
    window.location.hash = name;
    const hidesFocusedToggle = compactLayout?.matches === false && focused === mobileMenu;
    if (focusDestination || closesCompactOverlay || hidesFocusedPage || hidesFocusedToggle) breadcrumb.focus();
  }

  function shouldHandleRouteClick(item, event) {
    return !event.defaultPrevented && (item.tagName !== "A" ||
      (event.button === 0 && !event.ctrlKey && !event.metaKey && !event.shiftKey && !event.altKey));
  }

  navItems.forEach((item) => item.addEventListener("click", (event) => {
    if (!shouldHandleRouteClick(item, event) || !isKnownPage(item.dataset.page)) return;
    event.preventDefault();
    openPage(item.dataset.page);
  }));
  document.querySelectorAll("[data-open]").forEach((item) => {
    item.addEventListener("click", (event) => {
      if (!shouldHandleRouteClick(item, event)) return;
      if (!isKnownPage(item.dataset.open)) return;
      event.preventDefault();
      openPage(item.dataset.open, { focusDestination: true });
    });
  });

  function requestedPageName() {
    const requested = window.location.hash.replace(/^#/, "");
    return isKnownPage(requested) ? requested : "dashboard";
  }

  function restorePage(fromHistory = false) {
    const name = requestedPageName();
    // Browser Back/Forward must follow the same editor retirement rule as clicks.
    if (fromHistory && name !== "patients") finishPatientEditor();
    const focused = document.activeElement;
    const hidesFocusedPage = fromHistory && pages.some((page) =>
      page.id !== "page-" + name && page.classList.contains("active") &&
      focused && page.contains(focused)
    );
    pages.forEach((page) => page.classList.toggle("active", page.id === "page-" + name));
    navItems.forEach((item) => {
      const active = item.dataset.page === name;
      item.classList.toggle("active", active);
      const current = item.getAttribute("aria-current");
      if (active && current !== "page") item.setAttribute("aria-current", "page");
      else if (!active && (current ?? null) !== null) item.removeAttribute("aria-current");
    });
    updatePageLabel(name);
    const closesOverlay = fromHistory && sidebar.classList.contains("open");
    // History can be delivered before the pending viewport change event.
    // On desktop the sidebar remains visible, but its mobile toggle does not.
    const hidesFocusedNavigation = fromHistory &&
      ((compactLayout?.matches === true && focused && sidebar.contains(focused)) ||
        (closesOverlay && compactLayout?.matches !== false &&
          (!focused || focused === document.body || sidebar.contains(focused))));
    const hidesFocusedToggle = fromHistory && compactLayout?.matches === false &&
      focused === mobileMenu;
    if (closesOverlay) setMobileMenuOpen(false);
    if (hidesFocusedNavigation || hidesFocusedPage || hidesFocusedToggle) breadcrumb.focus();
  }
  function reconcileHistoryPage() {
    // A queued notification may describe a route already made visible.
    const activePage = pages.find((page) => page.classList.contains("active"));
    if (activePage?.id !== "page-" + requestedPageName()) restorePage(true);
  }
  window.addEventListener("hashchange", reconcileHistoryPage);
  restorePage();

  document.getElementById("skipToPage").addEventListener("click", (event) => {
    if (event.defaultPrevented) return;
    const currentPage = pages.find((page) => page.classList.contains("active"));
    const heading = currentPage?.querySelector("h1");
    if (!heading) return;
    setMobileMenuOpen(false);
    heading.focus();
  });

  const root = document.documentElement;
  const themeButton = document.getElementById("themeToggle");
  const themeStatus = document.getElementById("themeStatus");
  function updateThemeControls() {
    const light = root.dataset.theme === "light";
    const pressed = String(light);
    const label = light ? "Jasny" : "Ciemny";
    if (themeButton && themeButton.getAttribute("aria-pressed") !== pressed) {
      themeButton.setAttribute("aria-pressed", pressed);
    }
    if (themeStatus && themeStatus.textContent !== label) themeStatus.textContent = label;
  }
  function toggleTheme() {
    const next = root.dataset.theme === "light" ? "dark" : "light";
    root.dataset.theme = next;
    updateThemeControls();
    try { window.localStorage.setItem("biofeedback-theme", next); } catch (_) { /* storage is optional */ }
  }
  function restoreThemePreference() {
    try {
      const saved = window.localStorage.getItem("biofeedback-theme");
      if (saved === "light" || saved === "dark") root.dataset.theme = saved;
      else delete root.dataset.theme;
    } catch (_) { /* storage is optional; retain the visible theme */ }
    updateThemeControls();
  }
  restoreThemePreference();
  themeButton?.addEventListener("click", toggleTheme);
  window.addEventListener("storage", (event) => {
    if (event.key !== "biofeedback-theme" && event.key !== null) return;
    let preferences;
    try { preferences = window.localStorage; } catch (_) { return; }
    if (event.storageArea !== preferences) return;
    // Read current storage even if the notification carries an invalid old value.
    restoreThemePreference();
  });
  mobileMenu.addEventListener("click", (event) => {
    if (event.defaultPrevented) return;
    if (compactLayout?.matches === false) {
      setMobileMenuOpen(false);
      if (document.activeElement === mobileMenu) breadcrumb.focus();
      return;
    }
    const opening = !sidebar.classList.contains("open");
    // Pointer activation need not move DOM focus to the toggle before closing.
    const restoreToggleFocus = !opening && sidebar.contains(document.activeElement);
    setMobileMenuOpen(opening);
    if (restoreToggleFocus) mobileMenu.focus();
    // The sidebar precedes this button in DOM order. Move keyboard focus
    // inside it so that the next Tab does not bypass the revealed controls.
    if (opening && document.activeElement === mobileMenu) {
      const navigationTarget = navItems.find((item) => item.getAttribute("aria-current") === "page") || navItems[0];
      navigationTarget?.focus();
    }
  });
  const handleCompactLayoutChange = () => {
    // Change notifications may arrive after the viewport has changed again.
    const menuOpen = sidebar.classList.contains("open");
    if (!compactLayout.matches) {
      if (menuOpen) setMobileMenuOpen(false);
      const focused = document.activeElement;
      if (focused === mobileMenu) breadcrumb.focus();
      else if (focused && quickModules?.contains(focused)) {
        const destination = navItems.find(item => item.dataset.page === focused.dataset.open);
        (destination || breadcrumb).focus();
      }
      return;
    }
    if (!menuOpen && sidebar.contains(document.activeElement)) {
      mobileMenu.focus();
    }
  };
  if (typeof compactLayout?.addEventListener === "function") {
    compactLayout.addEventListener("change", handleCompactLayoutChange);
  } else {
    compactLayout?.addListener?.(handleCompactLayoutChange);
  }
  window.addEventListener("pageshow", (event) => {
    if (!event.persisted) return;
    restoreThemePreference();
    reconcileHistoryPage();
    // A cached page may return with a different viewport before a change event.
    if (typeof compactLayout?.matches === "boolean") {
      handleCompactLayoutChange();
    }
  });
  document.addEventListener("focusin", (event) => {
    if (sidebar.classList.contains("open") && !sidebar.contains(event.target) &&
        !mobileMenu.contains(event.target)) {
      setMobileMenuOpen(false);
    }
  });
  document.addEventListener("click", (event) => {
    if (event.defaultPrevented || !sidebar.classList.contains("open") ||
        sidebar.contains(event.target) || mobileMenu.contains(event.target)) return;
    if (compactLayout?.matches === false) {
      handleCompactLayoutChange();
      return;
    }
    const restoreToggleFocus = sidebar.contains(document.activeElement);
    setMobileMenuOpen(false);
    if (restoreToggleFocus) mobileMenu.focus();
  });
  document.addEventListener("keydown", (event) => {
    if (!event.defaultPrevented && !event.isComposing &&
        !event.altKey && !event.ctrlKey && !event.metaKey && !event.shiftKey &&
        event.key === "Escape" && sidebar.classList.contains("open")) {
      // A resize can precede its media-query notification. Reconcile
      // only hidden focus and let other shortcuts handle Escape.
      if (compactLayout?.matches === false) {
        handleCompactLayoutChange();
        return;
      }
      event.preventDefault();
      const focused = document.activeElement;
      const restoreToggleFocus = !focused || focused === document.body || sidebar.contains(focused);
      setMobileMenuOpen(false);
      if (restoreToggleFocus) mobileMenu.focus();
    }
  });

  const authGate = document.getElementById("authGate");
  const appShell = document.getElementById("appShell");
  const loginForm = document.getElementById("loginForm");
  const loginMessage = document.getElementById("loginMessage");
  let loginMessageFromStartupCheck = false;
  function setLoginMessage(message, fromStartupCheck = false) {
    loginMessage.textContent = message;
    loginMessageFromStartupCheck = fromStartupCheck;
  }
  const loginButton = document.getElementById("loginButton");
  const currentUser = document.getElementById("currentUser");
  function initializeApiClient() {
    try {
      return window.BiofeedbackApi?.createApiClient?.() ?? null;
    } catch (_) {
      // Keep navigation and diagnostics available even if the client fails
      // to initialize. Treat this the same as an unavailable client.
      return null;
    }
  }

  const api = initializeApiClient();
  let manualEntryEpoch = 0;

  function showAuthenticated(user) {
    authGate.hidden = true;
    appShell.hidden = false;
    currentUser.textContent = user.username + " · " + user.role;
    setLoginMessage("");
    breadcrumb.focus();
    refreshSharedData();
  }

  let loginPending = false;
  loginForm.addEventListener("submit", async (event) => {
    event.preventDefault();
    if (loginPending || authGate.hidden) return;
    if (!api) {
      setLoginMessage("Klient API jest niedostępny.");
      return;
    }
    loginPending = true;
    // The pending guard suppresses duplicate submits without dropping focus.
    loginButton.setAttribute("aria-disabled", "true");
    setLoginMessage("Trwa uwierzytelnianie…");
    try {
      await api.login(
        document.getElementById("loginUsername").value,
        document.getElementById("loginPassword").value
      );
      const user = await api.getCurrentUser();
      showAuthenticated(user);
      document.getElementById("loginPassword").value = "";
    } catch (error) {
      setLoginMessage(error.message || "Logowanie nie powiodło się.");
      document.getElementById("loginPassword").value = "";
    } finally {
      loginPending = false;
      loginButton.removeAttribute("aria-disabled");
    }
  });

  const logoutButton = document.getElementById("logoutButton");
  let logoutPending = false;
  logoutButton.addEventListener("click", async () => {
    if (logoutPending || appShell.hidden) return;
    logoutPending = true;
    finishPatientEditor();
    // Retire pending form operations before waiting for remote logout.
    manualEntryEpoch += 1;
    // Keep keyboard focus on the control until the form becomes available.
    logoutButton.setAttribute("aria-disabled", "true");
    try {
      try {
        if (api) await api.logout();
      } catch (_) {
        // Local token is cleared by the client even if the server is unreachable.
      }
      appShell.hidden = true;
      authGate.hidden = false;
      currentUser.textContent = "";
      setMobileMenuOpen(false);
      clearResourceViews();
      setMessage("patientMessage", "");
      setMessage("measurementMessage", "");
      setMessage("trainingMessage", "");
      document.getElementById("loginPassword").value = "";
      setLoginMessage("Sesja została zakończona. Zaloguj się ponownie.");
      document.getElementById("loginUsername").focus();
    } finally {
      logoutPending = false;
      logoutButton.removeAttribute("aria-disabled");
    }
  });

  function setMessage(id, message) {
    const element = document.getElementById(id);
    if (element) element.textContent = message || "";
  }

  function setRefreshPending(id, pending) {
    const button = document.getElementById(id);
    if (!button) return;
    if (pending) button.setAttribute("aria-disabled", "true");
    else button.removeAttribute("aria-disabled");
  }

  function bindRefreshButton(id, refresh) {
    const button = document.getElementById(id);
    button?.addEventListener("click", () => {
      if (!api || logoutPending || appShell.hidden ||
          button.getAttribute("aria-disabled") === "true") return;
      return refresh();
    });
  }

  const patientEditDialog = document.getElementById("patientEditDialog");
  const patientEditForm = document.getElementById("patientEditForm");
  const patientEditFields = ["editPatientFirstName", "editPatientLastName", "editPatientHistory"]
    .map(id => document.getElementById(id));

  const patientEditSave = document.getElementById("savePatientEdit");
  const patientEditCancel = document.getElementById("cancelPatientEdit");

  function setPatientEditPending(pending, conflict = false) {
    patientEditFields.forEach(field => { if (field) field.readOnly = pending; });
    setRefreshPending("savePatientEdit", pending || conflict);
    setRefreshPending("cancelPatientEdit", pending);
  }

  function finishPatientEditor(saved = false) {
    const session = patientEditSession;
    if (!session) return;
    patientEditSession = null;
    patientEditFields.forEach(field => { if (field) field.value = ""; });
    setPatientEditPending(false);
    setMessage("patientEditMessage", "");
    if (patientEditDialog.open) patientEditDialog.close();
    // Navigation/logout can retire the dialog during a request. Keep the
    // per-card action locked until that request settles, without keeping the draft.
    if (!session.pending) session.resolve(saved);
  }

  function openPatientEditor(patient, save) {
    if (patientEditSession) return Promise.resolve(false);
    if (!patientEditDialog?.showModal || !patientEditForm || !patientEditSave ||
        !patientEditCancel || patientEditFields.some(field => !field)) {
      setMessage("patientMessage", "Edytor kart nie jest dostępny w tej przeglądarce.");
      return Promise.resolve(false);
    }
    const values = [patient.firstName, patient.lastName, patient.medicalHistory];
    patientEditFields.forEach((field, index) => {
      field.value = typeof values[index] === "string" ? values[index] : "";
    });
    setPatientEditPending(false);
    setMessage("patientEditMessage", "");
    return new Promise(resolve => {
      patientEditSession = { resolve, save, pending: false, conflict: false };
      try { patientEditDialog.showModal(); }
      catch (_) {
        finishPatientEditor();
        setMessage("patientMessage", "Nie można otworzyć edytora karty.");
      }
    });
  }

  patientEditForm?.addEventListener("submit", async event => {
    event.preventDefault();
    const session = patientEditSession;
    if (!session || session.pending || session.conflict || logoutPending || appShell.hidden) return;
    const [first, last, history] = patientEditFields;
    const firstName = first.value.trim(), lastName = last.value.trim();
    if (!firstName || !lastName) {
      setMessage("patientEditMessage", "Podaj imię i nazwisko.");
      (!firstName ? first : last).focus();
      return;
    }
    session.pending = true;
    setPatientEditPending(true);
    setMessage("patientEditMessage", "Trwa zapisywanie zmian…");
    let saved = false;
    try {
      saved = await session.save({ firstName, lastName, medicalHistory: history.value });
      session.pending = false;
      if (patientEditSession === session) finishPatientEditor(saved);
      else session.resolve(saved);
    } catch (error) {
      session.pending = false;
      if (patientEditSession !== session) {
        session.resolve(false);
        return;
      }
      session.conflict = error?.status === 409 || error?.status === 412;
      setPatientEditPending(false, session.conflict);
      setMessage("patientEditMessage", session.conflict
        ? "Zmieniła się wersja karty. Zachowaj potrzebne zmiany, anuluj, odśwież kartę i porównaj dane."
        : "Nie potwierdzono zapisu. Sprawdź połączenie i spróbuj ponownie; wpisane dane pozostają w formularzu.");
    }
  });
  patientEditCancel?.addEventListener("click", () => {
    if (!patientEditSession?.pending) finishPatientEditor();
  });
  patientEditDialog?.addEventListener("cancel", event => {
    event.preventDefault();
    if (!patientEditSession?.pending) finishPatientEditor();
  });
  patientEditDialog?.addEventListener("close", () => {
    if (!patientEditDialog.open) finishPatientEditor();
  });

  function clearResourceViews() {
    finishPatientEditor();
    ["refreshPatients", "refreshMeasurements", "refreshTraining"].forEach(id => setRefreshPending(id, false));
    patientRefreshId += 1;
    patientCardActions.clear();
    discardPatientSearch(true);
    measurementRefreshId += 1;
    discardMeasurementHistory(true);
    trainingRefreshId += 1;
    discardTrainingHistory(true);
    // Do not keep selections or unsaved drafts from the ended session.
    ["patientForm", "trainingEntryForm", "gameEntryForm"].forEach((id) => {
      document.getElementById(id)?.reset?.();
    });
    ["savePatientButton", "saveTrainingEntry", "saveGameEntry"].forEach((id) => {
      const button = document.getElementById(id);
      if (button) button.disabled = false;
    });
    setManualEntryPending("trainingEntryForm", false);
    setManualEntryPending("gameEntryForm", false);
    populatePatientSelectors([]);
    ["patientRecords", "measurementRecords", "trainingSessions", "trainingResults",
     "gameSessions", "gameResults"].forEach((id) => {
      const element = document.getElementById(id);
      if (element) {
        element.replaceChildren();
        element.removeAttribute("role");
        element.removeAttribute("aria-labelledby");
        element.removeAttribute("aria-busy");
      }
    });
  }

  function historyLabel(value) {
    if (typeof value === "string") return value.trim() || undefined;
    return Number.isFinite(value) ? String(value) : undefined;
  }

  // Match accents only in the local search index, never in displayed or stored data.
  function resourceSearchKey(value) {
    // ASCII text already has canonical form and contains no accent marks.
    if (!/[^\x00-\x7f]/.test(value)) return value.toLowerCase().trim();
    return value.toLowerCase().normalize("NFD")
      .replace(/\p{M}/gu, "").replace(/ł/g, "l").trim();
  }

  function historyStatus(value) {
    return (typeof value === "string" && value.trim()) || "brak danych";
  }

  function firstHistoryLabel(...values) {
    for (const value of values) {
      const label = historyLabel(value);
      if (label !== undefined) return label;
    }
    return "Rekord bez tytułu";
  }

  const isHistoryRecord = (item) =>
    item !== null && typeof item === "object" && !Array.isArray(item);

  function historyRecordCount(items) {
    return Array.isArray(items) && items.every(isHistoryRecord)
      ? items.length : "brak danych";
  }

  function patientDisplayName(patient) {
    const { firstName, lastName } = patient;
    const first = typeof firstName === "string" ? firstName.trim() : "";
    const last = typeof lastName === "string" ? lastName.trim() : "";
    return first && last ? first + " " + last : first || last || "Pacjent";
  }

  function renderSimpleCollection(containerId, items, titleFor, detailFor, emptyText = "Brak zapisanych rekordów.") {
    const container = document.getElementById(containerId);
    if (!container) return;
    container.replaceChildren();
    if (!items.length) {
      container.removeAttribute("role");
      container.removeAttribute("aria-labelledby");
      const empty = document.createElement("p");
      empty.className = "muted";
      empty.textContent = emptyText;
      container.append(empty);
      return;
    }
    if (container.getAttribute("role") !== "list") container.setAttribute("role", "list");
    const titleId = containerId + "Title";
    if (document.getElementById(titleId)) container.setAttribute("aria-labelledby", titleId);
    // Bound the variadic call size while reducing writes to the live list.
    const batchSize = 128;
    const batch = [];
    items.forEach((record) => {
      const card = document.createElement("div");
      card.setAttribute("role", "listitem");
      card.className = "resource-card";
      const content = document.createElement("div");
      const title = document.createElement("h3");
      title.textContent = titleFor(record);
      const detail = document.createElement("p");
      detail.textContent = detailFor(record);
      content.append(title, detail);
      card.append(content);
      batch.push(card);
      if (batch.length === batchSize) {
        container.append(...batch);
        batch.length = 0;
      }
    });
    if (batch.length) container.append(...batch);
  }

  let patientRefreshId = 0;
  const patientCardActions = new Map();
  // Keep the existing card nodes only for the current validated list.
  let patientSearchRows = null;
  let patientSearchQueryRendered = null;

  function discardPatientSearch(clearQuery = false) {
    patientSearchRows = null;
    patientSearchQueryRendered = null;
    const search = document.getElementById("patientSearch");
    if (search) {
      search.disabled = true;
      if (clearQuery) search.value = "";
    }
    setMessage("patientSearchMessage", "");
  }

  function renderPatientSearch() {
    if (patientSearchRows === null) return;
    const container = document.getElementById("patientRecords");
    if (!container) return;
    const query = resourceSearchKey(document.getElementById("patientSearch")?.value || "");
    if (query === patientSearchQueryRendered) return;
    const terms = query ? [...new Set(query.split(/\s+/))] : [];
    let shown = patientSearchRows;
    if (terms.length === 1) {
      const term = terms[0];
      shown = [];
      for (const row of patientSearchRows) {
        if (row.searchText.includes(term)) shown.push(row);
      }
    } else if (terms.length > 1) {
      shown = patientSearchRows.filter(row => terms.every(term => row.searchText.includes(term)));
    }
    if (!shown.length) {
      setCollectionStatus("patientRecords", patientSearchRows.length
        ? "Nie znaleziono pasujących kart pacjentów." : "Brak kart pacjentów.");
    } else {
      container.replaceChildren();
      if (container.getAttribute("role") !== "list") container.setAttribute("role", "list");
      if (container.getAttribute("aria-labelledby") !== "patientRecordsTitle") {
        container.setAttribute("aria-labelledby", "patientRecordsTitle");
      }
      // Bound the variadic append while reattaching the existing card nodes.
      const batch = [];
      for (const row of shown) {
        batch.push(row.card);
        if (batch.length === 128) {
          container.append(...batch);
          batch.length = 0;
        }
      }
      if (batch.length) container.append(...batch);
    }
    setMessage("patientSearchMessage", terms.length
      ? "Widoczne: " + shown.length + "/" + patientSearchRows.length + " pobranych kart." : "");
    patientSearchQueryRendered = query;
  }

  async function refreshPatients(savedMessage = "") {
    const refreshMessage = (message) => savedMessage ? savedMessage + " " + message : message;
    const refreshId = ++patientRefreshId;
    setRefreshPending("refreshPatients", true);
    discardPatientSearch();
    const container = document.getElementById("patientRecords");
    container?.setAttribute("aria-busy", "true");
    setCollectionStatus("patientRecords", "Pobieranie listy kart pacjentów…");
    setMessage("patientMessage", refreshMessage("Odświeżanie kart pacjentów…"));
    try {
      const response = await api.getPatients();
      if (refreshId !== patientRefreshId || !container) return;
      const items = response?.items;
      const ids = new Set();
      if (!Array.isArray(items) || items.some((item) => {
        if (!item || typeof item !== "object" || Array.isArray(item)) return true;
        const id = item.id;
        // A select serializes IDs as strings; numeric 42 and text "42"
        // cannot identify two distinct options.
        const usable = typeof id === "string" ? id.trim() !== "" : Number.isSafeInteger(id);
        if (!usable || ids.has(String(id))) return true;
        ids.add(String(id));
        return false;
      })) {
        populatePatientSelectors([]);
        setCollectionStatus("patientRecords", "Nie udało się odświeżyć tej listy.");
        setMessage("patientMessage", refreshMessage("Nie można odczytać listy kart pacjentów."));
        return;
      }
      const rows = [];
      const displayNames = [];
      items.forEach((patient) => {
        const card = document.createElement("div");
        card.setAttribute("role", "listitem");
        card.className = "resource-card";
        const content = document.createElement("div");
        const title = document.createElement("h3");
        const name = patientDisplayName(patient);
        displayNames.push(name);
        const cardLabel = name + " · ID " + patient.id;
        title.textContent = name;
        const detail = document.createElement("p");
        const version = historyLabel(patient.version) ?? "brak danych";
        detail.textContent = "Wersja " + version + " · ID " + patient.id;
        content.append(title, detail);

        const actions = document.createElement("div");
        actions.className = "resource-actions";
        const edit = document.createElement("button");
        edit.type = "button";
        edit.textContent = "Edytuj";
        edit.setAttribute("aria-label", "Edytuj kartę: " + cardLabel);
        const remove = document.createElement("button");
        remove.type = "button";
        remove.className = "danger";
        remove.textContent = "Usuń";
        remove.setAttribute("aria-label", "Usuń kartę: " + cardLabel);
        const actionKey = String(patient.id);
        const markPending = (pending) => {
          for (const button of [edit, remove]) {
            if (pending) button.setAttribute("aria-disabled", "true");
            else button.removeAttribute("aria-disabled");
          }
        };
        const previousAction = patientCardActions.get(actionKey);
        if (previousAction) {
          previousAction.markCurrent = markPending;
          markPending(true);
        }
        const withCardAction = (action) => async () => {
          if (logoutPending || appShell.hidden || refreshId !== patientRefreshId ||
              patientCardActions.has(actionKey)) return;
          const state = { markCurrent: markPending };
          const ownsAction = () => patientCardActions.get(actionKey) === state;
          const isCurrentSession = () => ownsAction() && !logoutPending && !appShell.hidden;
          patientCardActions.set(actionKey, state);
          markPending(true);
          try {
            await action(isCurrentSession);
          } finally {
            if (ownsAction()) {
              patientCardActions.delete(actionKey);
              state.markCurrent(false);
            }
            markPending(false);
          }
        };
        edit.addEventListener("click", withCardAction(async (isCurrentSession) => {
          const saved = await openPatientEditor(patient, async changes => {
            if (!isCurrentSession()) return false;
            await api.updatePatient(patient.id, patient.version, {
              ...changes, pesel: patient.pesel || "",
              birthDate: patient.birthDate || "", gender: patient.gender || ""
            });
            return true;
          });
          if (saved && isCurrentSession()) await refreshPatients("Karta została zaktualizowana.");
        }));
        remove.addEventListener("click", withCardAction(async (isCurrentSession) => {
          if (!window.confirm("Usunąć kartę pacjenta: " + cardLabel + "?")) return;
          try {
            await api.deletePatient(patient.id, patient.version);
            if (isCurrentSession()) await refreshPatients("Karta została usunięta.");
          } catch (error) {
            if (isCurrentSession()) setMessage("patientMessage", error.message || "Nie udało się usunąć karty.");
          }
        }));
        actions.append(edit, remove);
        card.append(content, actions);
        rows.push({ card, searchText: resourceSearchKey(name + " " + patient.id) });
      });
      patientSearchRows = rows;
      const search = document.getElementById("patientSearch");
      if (search) search.disabled = false;
      renderPatientSearch();
      setMessage("patientMessage", refreshMessage("Pobrano kart: " + items.length));
      populatePatientSelectors(items, displayNames);
    } catch {
      if (refreshId !== patientRefreshId) return;
      discardPatientSearch();
      populatePatientSelectors([]);
      setCollectionStatus("patientRecords", "Nie udało się odświeżyć tej listy.");
      setMessage("patientMessage", refreshMessage("Nie można pobrać kart pacjentów."));
    } finally {
      if (refreshId === patientRefreshId) {
        container?.setAttribute("aria-busy", "false");
        setRefreshPending("refreshPatients", false);
      }
    }
  }

  function markMeasurementsUnavailable() {
    discardMeasurementHistory();
    setCollectionStatus("measurementRecords", "Nie udało się odświeżyć tej listy.");
    setMessage("measurementMessage", "Nie można pobrać pomiarów.");
  }

  let measurementRefreshId = 0;
  // Retain display summaries only, not raw measurement samples.
  let measurementHistoryRows = null;
  let lastMeasurementRender = null;
  const measurementOrderCache = new Map();

  function discardMeasurementHistory(clearQuery = false) {
    measurementHistoryRows = null;
    lastMeasurementRender = null;
    measurementOrderCache.clear();
    const search = document.getElementById("measurementSearch");
    if (search) {
      search.disabled = true;
      if (clearQuery) search.value = "";
    }
    const sort = document.getElementById("measurementSort");
    if (sort) {
      sort.disabled = true;
      if (clearQuery) sort.value = "server";
    }
  }

  function measurementStartTime(value, dayCache) {
    // Do not infer a timezone for legacy or malformed timestamps.
    if (typeof value !== "string" ||
        !/^\d{4}-\d{2}-\d{2}(?:T\d{2}:\d{2}:\d{2}(?:\.\d+)?(?:Z|[+-]\d{2}:\d{2}))?$/.test(value)) return null;
    const dayText = value.slice(0, 10);
    if (dayText !== dayCache.text) {
      // Reuse calendar validation for consecutive rows on the same day.
      const day = Date.parse(dayText);
      dayCache.text = dayText;
      dayCache.time = Number.isFinite(day) && new Date(day).toISOString().slice(0, 10) === dayText ? day : null;
    }
    if (dayCache.time === null) return null;
    const time = value.length === 10 ? dayCache.time : Date.parse(value);
    return Number.isFinite(time) ? time : null;
  }

  function renderMeasurementHistory() {
    if (measurementHistoryRows === null) return;
    const query = resourceSearchKey(document.getElementById("measurementSearch")?.value || "").replace(/\s+/g, " ");
    const order = document.getElementById("measurementSort")?.value;
    const container = document.getElementById("measurementRecords");
    if (container && lastMeasurementRender?.container === container &&
        lastMeasurementRender.query === query && lastMeasurementRender.order === order) return;
    let terms = query ? query.split(/\s+/) : [];
    // Repeated terms cannot change an AND search result.
    if (terms.length > 1) terms = [...new Set(terms)];
    const sorted = order === "newest" || order === "oldest";
    // Reuse an unfiltered sort for later searches with the same ordering.
    // Cache at most the two validated orders; a first narrow search still only sorts its matches.
    const cached = sorted ? measurementOrderCache.get(order) : undefined;
    const source = cached ?? measurementHistoryRows;
    let rows = terms.length ? source.filter(row =>
      terms.every(term => row.searchText.includes(term))) : source;
    if (sorted && !cached) {
      rows = [...rows].sort((a, b) => {
        if (a.startTime === null) return b.startTime === null ? 0 : 1;
        if (b.startTime === null) return -1;
        return order === "newest" ? b.startTime - a.startTime : a.startTime - b.startTime;
      });
      if (!terms.length) measurementOrderCache.set(order, rows);
    }
    const total = measurementHistoryRows.length;
    const emptyText = total && terms.length
      ? "Nie znaleziono pasujących sesji pomiarowych." : "Brak zapisanych sesji pomiarowych.";
    renderSimpleCollection("measurementRecords", rows, row => row.title, row => row.detail, emptyText);
    const message = total ? "Pobrano sesji: " + total : emptyText;
    const statusText = message + (total && terms.length ? ". Widoczne: " + rows.length + "/" + total + "." : "");
    const status = document.getElementById("measurementMessage");
    // A sort or different search can leave the live status text unchanged.
    if (status && status.textContent !== statusText) status.textContent = statusText;
    lastMeasurementRender = container ? {container, query, order} : null;
  }

  async function refreshMeasurements() {
    if (!api) return;
    const refreshId = ++measurementRefreshId;
    setRefreshPending("refreshMeasurements", true);
    discardMeasurementHistory();
    const records = document.getElementById("measurementRecords");
    records?.setAttribute("aria-busy", "true");
    setCollectionStatus("measurementRecords", "Pobieranie listy pomiarów…");
    setMessage("measurementMessage", "Odświeżanie pomiarów…");
    try {
      const response = await api.listResources("measurements");
      if (refreshId !== measurementRefreshId) return;
      const items = response?.items;
      if (!Array.isArray(items) || items.some((item) =>
        !item || typeof item !== "object" || Array.isArray(item))) {
        markMeasurementsUnavailable();
        return;
      }
      const dayCache = { text: null, time: null };
      measurementHistoryRows = items.map(item => {
        const parts = [];
        parts.push("Status: " + historyStatus(item.status));
        const sampleCount = item.sample_count;
        parts.push("Próbki: " + (Number.isSafeInteger(sampleCount) && sampleCount >= 0
          ? sampleCount : "brak danych"));
        parts.push("Serie: " + historyRecordCount(item.series));
        const version = historyLabel(item.version);
        if (version !== undefined) parts.push("Wersja: " + version);
        return {
          title: firstHistoryLabel(item.started_at, item.session_id, item.id),
          startTime: measurementStartTime(item.started_at, dayCache),
          detail: parts.join(" · "),
          searchText: historySearchKey([item.started_at, item.session_id, item.id, item.status])
        };
      });
      const search = document.getElementById("measurementSearch");
      if (search) search.disabled = false;
      const sort = document.getElementById("measurementSort");
      if (sort) sort.disabled = false;
      renderMeasurementHistory();
    } catch {
      if (refreshId !== measurementRefreshId) return;
      markMeasurementsUnavailable();
    } finally {
      if (refreshId === measurementRefreshId) {
        records?.setAttribute("aria-busy", "false");
        setRefreshPending("refreshMeasurements", false);
      }
    }
  }

  function setCollectionStatus(id, text) {
    const container = document.getElementById(id);
    if (!container) return;
    container.removeAttribute("role");
    container.removeAttribute("aria-labelledby");
    const message = document.createElement("p");
    message.className = "muted";
    message.textContent = text;
    container.replaceChildren(message);
  }

  let trainingRefreshId = 0;
  // Only projected display fields are retained for the current session.
  const trainingHistoryRows = new Map();

  function discardTrainingHistory(clearQuery = false) {
    trainingHistoryRows.clear();
    const search = document.getElementById("trainingHistorySearch");
    if (search) {
      search.disabled = true;
      if (clearQuery) search.value = "";
    }
    const order = document.getElementById("trainingHistoryOrder");
    if (order) {
      order.disabled = true;
      if (clearQuery) order.value = "server";
    }
    setMessage("trainingSearchMessage", "");
  }

  function historySearchKey(values) {
    let text = "";
    for (const value of values) {
      const label = historyLabel(value);
      if (label !== undefined) text += text ? " " + label : label;
    }
    return resourceSearchKey(text);
  }

  const compareTrainingTitles = new Intl.Collator("pl", { numeric: true, sensitivity: "base" }).compare;

  function orderTrainingRows(id, rows, order) {
    if (order === "title-asc") {
      return [...rows].sort((a, b) => compareTrainingTitles(a.title, b.title));
    }
    if (order === "result-desc" && id !== "trainingSessions") {
      const compareResults = (a, b) => {
        if (a.result === null) return b.result === null ? 0 : 1;
        if (b.result === null) return -1;
        return b.result - a.result;
      };
      // Filtering preserves row order. Avoid copying and sorting when the
      // visible sequence already has the desired stable result order.
      for (let i = 1; i < rows.length; i++) {
        if (compareResults(rows[i - 1], rows[i]) > 0) return [...rows].sort(compareResults);
      }
    }
    return rows;
  }

  // A refresh replaces these arrays; do not retain discarded history snapshots.
  const sortedTrainingTitles = new WeakMap();
  const sortedTrainingResults = new WeakMap();
  function orderTrainingSnapshot(id, rows, order, fullSnapshot) {
    if (!fullSnapshot || (order !== "title-asc" && (order !== "result-desc" || id === "trainingSessions"))) {
      return orderTrainingRows(id, rows, order);
    }
    const cache = order === "title-asc" ? sortedTrainingTitles : sortedTrainingResults;
    const cached = cache.get(rows);
    if (cached !== undefined) return cached;
    const sorted = orderTrainingRows(id, rows, order);
    cache.set(rows, sorted);
    return sorted;
  }

  function renderTrainingHistory(onlyId = null) {
    if (!trainingHistoryRows.size) return;
    const query = resourceSearchKey(document.getElementById("trainingHistorySearch")?.value || "");
    const terms = query ? [...new Set(query.split(/\s+/))] : [];
    let visible = 0;
    let total = 0;
    const order = document.getElementById("trainingHistoryOrder")?.value;
    for (const [id, panel] of trainingHistoryRows) {
      const { rows, emptyText } = panel;
      let filtered = rows;
      // A late panel or sort change may reuse the same normalized filter.
      // Refresh discards the panel entries along with their cached matches.
      if (terms.length) {
        if (panel.filterQuery !== query) {
          panel.filtered = rows.filter(row => terms.every(term => row.searchText.includes(term)));
          panel.filterQuery = query;
        }
        filtered = panel.filtered;
      } else {
        panel.filterQuery = undefined;
        panel.filtered = undefined;
      }
      total += rows.length;
      visible += filtered.length;
      if (onlyId === null || id === onlyId) {
        const shown = orderTrainingSnapshot(id, filtered, order, terms.length === 0);
        renderSimpleCollection(id, shown, row => row.title, row => row.detail,
          rows.length && terms.length ? "Nie znaleziono pasujących rekordów." : emptyText);
      }
    }
    const status = document.getElementById("trainingSearchMessage");
    const message = terms.length ? "Widoczne: " + visible + "/" + total + " pobranych rekordów." : "";
    // Ordering and equivalent filters can leave the live status text unchanged.
    if (status && status.textContent !== message) status.textContent = message;
  }

  async function refreshTraining() {
    if (!api) return;
    const refreshId = ++trainingRefreshId;
    setRefreshPending("refreshTraining", true);
    discardTrainingHistory();
    const collections = [
      ["trainingSessions", () => api.getTrainingSessions(),
        (item) => firstHistoryLabel(item.started_at, item.session_id, item.id),
        (item) => "Status: " + historyStatus(item.status) + " · Ćwiczenia: " +
          historyRecordCount(item.exercise_results), "Brak zapisanych sesji treningowych."],
      ["trainingResults", () => api.getTrainingResults(),
        (item) => firstHistoryLabel(item.exercise_name, item.id),
        (item) => "Powtórzenia: " + (Number.isSafeInteger(item.completed_repetitions)
          && item.completed_repetitions >= 0 ? item.completed_repetitions : "brak danych") +
          " · Maks. siła: " + (Number.isFinite(item.maximum_peak_force_n)
            ? `${item.maximum_peak_force_n} N` : "brak odczytu"), "Brak zapisanych wyników ćwiczeń."],
      ["gameSessions", () => api.getGameSessions(),
        (item) => firstHistoryLabel(item.game_id, item.id),
        (item) => "Wynik: " + (Number.isFinite(item.score) ? item.score : "brak danych") + " · Status: " + historyStatus(item.status), "Brak zapisanych sesji gier."],
      ["gameResults", () => api.getGameResults(),
        (item) => firstHistoryLabel(item.game_id, item.id),
        (item) => "Wynik: " + (Number.isFinite(item.score) ? item.score : "brak danych") + " · Sesja treningowa: " +
          (historyLabel(item.training_session_id) ?? "brak danych"), "Brak zapisanych wyników gier."]
    ];
    setMessage("trainingMessage", "Odświeżanie historii…");
    for (const [id] of collections) {
      document.getElementById(id)?.setAttribute("aria-busy", "true");
      setCollectionStatus(id, "Pobieranie tej listy…");
    }
    let settled = 0;
    let unavailable = 0;
    let nonempty = 0;
    const receivedCounts = new Map();
    const unavailableIds = new Set();
    const describeCounts = () => [
      ["trainingSessions", "Sesje treningowe"],
      ["trainingResults", "Wyniki ćwiczeń"],
      ["gameSessions", "Sesje gier"],
      ["gameResults", "Wyniki gier"]
    ].map(([id, label]) => label + ": " + (receivedCounts.get(id) ??
      (unavailableIds.has(id) ? "niedostępne" : "oczekiwanie"))).join("; ");
    try {
      await Promise.all(collections.map(async ([id, load, titleFor, detailFor, emptyText]) => {
        let items;
        try {
          items = (await load())?.items;
        } catch {
          items = null;
        }
        if (refreshId !== trainingRefreshId) return;

        if (Array.isArray(items) && items.every((item) =>
          item && typeof item === "object" && !Array.isArray(item))) {
          if (items.length) nonempty += 1;
          receivedCounts.set(id, items.length);
          const rows = items.map(item => {
            const title = titleFor(item);
            const detail = detailFor(item);
            const value = id === "trainingResults" ? item.maximum_peak_force_n
              : id === "trainingSessions" ? null : item.score;
            return {
              title, detail, result: Number.isFinite(value) ? value : null,
              searchText: historySearchKey([title, detail, item.id, item.session_id, item.training_session_id,
                item.game_id, item.exercise_name, item.started_at, item.status])
            };
          });
          trainingHistoryRows.set(id, { rows, emptyText });
          const search = document.getElementById("trainingHistorySearch");
          if (search) search.disabled = false;
          const order = document.getElementById("trainingHistoryOrder");
          if (order) order.disabled = false;
          renderTrainingHistory(id);
        } else {
          setCollectionStatus(id, "Nie udało się odświeżyć tej listy.");
          unavailable += 1;
          unavailableIds.add(id);
        }
        document.getElementById(id)?.setAttribute("aria-busy", "false");
        settled += 1;
        if (settled < collections.length) {
          setMessage("trainingMessage", "Odświeżanie historii… Sprawdzono listy: " +
            settled + "/" + collections.length + ". Niepobrane: " + unavailable +
            ". Pobrane rekordy — " + describeCounts() + ".");
        }
      }));
      if (refreshId !== trainingRefreshId) return;
      const message = unavailable === 0
        ? (nonempty === 0 ? "Brak zapisanych treningów i gier." : "Historia została odświeżona.")
        : unavailable === collections.length ? "Nie można pobrać historii treningu i gier."
        : "Odświeżono część historii. Niepobrane listy są oznaczone.";
      setMessage("trainingMessage", message + " Pobrane listy: " +
        (collections.length - unavailable) + "/" + collections.length +
        ". Niepobrane: " + unavailable + ". Pobrane rekordy — " + describeCounts() + ".");
      return unavailable === 0;
    } finally {
      if (refreshId === trainingRefreshId) setRefreshPending("refreshTraining", false);
    }
  }

  function refreshSharedData() {
    if (!api) return;
    refreshPatients();
    refreshMeasurements();
    refreshTraining();
  }

  const patientForm = document.getElementById("patientForm");
  if (patientForm) {
    patientForm.addEventListener("submit", async (event) => {
      event.preventDefault();
      const button = document.getElementById("savePatientButton");
      if (button.disabled || logoutPending || appShell.hidden) return;
      const entryEpoch = manualEntryEpoch;
      const isCurrentEntry = () => entryEpoch === manualEntryEpoch && !logoutPending && !appShell.hidden;
      button.disabled = true;
      try {
        await api.createPatient({
          firstName: document.getElementById("patientFirstName").value.trim(),
          lastName: document.getElementById("patientLastName").value.trim(),
          pesel: document.getElementById("patientPesel").value.trim(),
          medicalHistory: document.getElementById("patientMedicalHistory").value
        });
        if (!isCurrentEntry()) return;
        patientForm.reset();
        await refreshPatients("Karta została utworzona.");
      } catch (error) {
        if (isCurrentEntry()) setMessage("patientMessage", error.message || "Nie udało się utworzyć karty.");
      } finally {
        if (isCurrentEntry()) button.disabled = false;
      }
    });
  }

  function populatePatientSelectors(patients, displayNames) {
    const selectors = ["trainingPatient", "gamePatient"]
      .map((id) => document.getElementById(id)).filter(Boolean);
    if (!selectors.length) return;
    const savedSelections = selectors.map(select => select.value);
    for (const select of selectors) select.replaceChildren(new Option("Wybierz pacjenta", ""));
    // Share the formatted label, not the DOM option, between selectors.
    patients.forEach((patient, index) => {
      const name = displayNames?.[index] ?? patientDisplayName(patient);
      const label = name + " · " + patient.id;
      for (const select of selectors) select.add(new Option(label, patient.id));
    });
    let previousSelection;
    let previousFound = false;
    selectors.forEach((select, index) => {
      const selected = savedSelections[index];
      // The placeholder is already selected; it cannot refer to a record.
      if (selected === "") return;
      if (index === 0 || selected !== previousSelection) {
        previousSelection = selected;
        previousFound = patients.some((patient) => String(patient.id) === selected);
      }
      if (previousFound) select.value = selected;
    });
  }

  // Field groups remain locked for the whole two-request manual write.
  function setManualEntryPending(formId, pending) {
    const groups = {
      trainingEntryForm: ["trainingPatient", "trainingExercise", "trainingSeries", "trainingRepetitions", "trainingTargetForce"],
      gameEntryForm: ["gamePatient", "gameIdentifier", "gameExerciseName", "gameScore"]
    };
    for (const id of groups[formId] || []) {
      const field = document.getElementById(id);
      if (field) field.disabled = pending;
    }
    const form = document.getElementById(formId);
    if (pending) form?.setAttribute("aria-busy", "true");
    else form?.removeAttribute("aria-busy");
  }

  const trainingEntryForm = document.getElementById("trainingEntryForm");
  trainingEntryForm?.addEventListener("submit", async (event) => {
    event.preventDefault();
    const button = document.getElementById("saveTrainingEntry");
    if (button.disabled || logoutPending || appShell.hidden) return;
    const entryEpoch = manualEntryEpoch;
    const isCurrentEntry = () => entryEpoch === manualEntryEpoch && !logoutPending && !appShell.hidden;
    button.disabled = true;
    setManualEntryPending("trainingEntryForm", true);
    let writeStage = "validation";
    try {
      const patientId = document.getElementById("trainingPatient").value;
      const exercise = document.getElementById("trainingExercise").value.trim();
      const seriesInput = document.getElementById("trainingSeries").value.trim();
      const repetitionsInput = document.getElementById("trainingRepetitions").value.trim();
      const series = seriesInput === "" ? NaN : Number(seriesInput);
      const repetitions = repetitionsInput === "" ? NaN : Number(repetitionsInput);
      const targetRaw = document.getElementById("trainingTargetForce").value;
      const targetForce = targetRaw === "" ? null : Number(targetRaw);
      if (!patientId || !exercise || !Number.isSafeInteger(series) || !Number.isSafeInteger(repetitions) ||
          series < 0 || repetitions < 0 || (targetForce !== null && (!Number.isFinite(targetForce) || targetForce < 0))) {
        throw new Error("Sprawdź pacjenta oraz wartości treningu.");
      }
      const startedAt = new Date().toISOString();
      writeStage = "session";
      const session = await api.createTrainingSession({
        patient_id: patientId, started_at: startedAt, status: "completed",
        source_client: "webui", source_mode: "manual_entry",
        exercise_results: [{ exercise_name: exercise, completed_series: series,
          completed_repetitions: repetitions, target_force_n: targetForce }]
      });
      if (!isCurrentEntry()) return;
      if (historyLabel(session?.id) === undefined) throw new Error("Brak potwierdzonego identyfikatora sesji.");
      writeStage = "result";
      const result = await api.createTrainingResult({
        training_session_id: session.id, patient_id: patientId,
        exercise_name: exercise, completed_series: series,
        completed_repetitions: repetitions, target_force_n: targetForce,
        source_client: "webui", source_mode: "manual_entry"
      });
      if (!isCurrentEntry()) return;
      if (typeof result?.id !== "string" || !result.id.trim()) throw new Error("Brak potwierdzonego identyfikatora wyniku.");
      writeStage = "complete";
      trainingEntryForm.reset();
      const historyComplete = await refreshTraining();
      if (isCurrentEntry()) setMessage("trainingMessage",
        "Sesja i wynik treningu zostały zapisane na serwerze." +
        (historyComplete === false ? " Nie udało się odświeżyć wszystkich list historii." : ""));
    } catch (error) {
      if (isCurrentEntry()) {
        if (writeStage === "session" || writeStage === "result") {
          const message = writeStage === "result"
            ? "Sesja została zapisana. Nie potwierdzono zapisu wyniku."
            : "Nie potwierdzono zapisu sesji.";
          await refreshTraining();
          if (isCurrentEntry()) setMessage("trainingMessage", message + " Sprawdź historię przed ponowieniem, aby nie powielić zapisu.");
        } else if (writeStage === "complete") {
          setMessage("trainingMessage", "Zapis potwierdzony, nie udało się odświeżyć historii.");
        } else {
          setMessage("trainingMessage", error.message || "Sprawdź wprowadzone dane.");
        }
      }
    } finally {
      if (isCurrentEntry()) {
        button.disabled = false;
        setManualEntryPending("trainingEntryForm", false);
      }
    }
  });

  const gameEntryForm = document.getElementById("gameEntryForm");
  gameEntryForm?.addEventListener("submit", async (event) => {
    event.preventDefault();
    const button = document.getElementById("saveGameEntry");
    if (button.disabled || logoutPending || appShell.hidden) return;
    const entryEpoch = manualEntryEpoch;
    const isCurrentEntry = () => entryEpoch === manualEntryEpoch && !logoutPending && !appShell.hidden;
    button.disabled = true;
    setManualEntryPending("gameEntryForm", true);
    let writeStage = "validation";
    try {
      const patientId = document.getElementById("gamePatient").value;
      const gameId = document.getElementById("gameIdentifier").value.trim();
      const exerciseName = document.getElementById("gameExerciseName").value.trim();
      const scoreInput = document.getElementById("gameScore").value.trim();
      const score = scoreInput === "" ? NaN : Number(scoreInput);
      if (!patientId || !gameId || !Number.isSafeInteger(score) || score < 0) {
        throw new Error("Sprawdź pacjenta, identyfikator gry i wynik.");
      }
      writeStage = "session";
      const session = await api.createGameSession({
        game_id: gameId, patient_id: patientId, score,
        status: "completed", started_at: new Date().toISOString(),
        source_client: "webui", source_mode: "manual_entry"
      });
      if (!isCurrentEntry()) return;
      if (historyLabel(session?.id) === undefined) throw new Error("Brak potwierdzonego identyfikatora sesji.");
      writeStage = "result";
      const result = await api.createGameResult({
        game_id: gameId, patient_id: patientId,
        game_session_id: session.id, score,
        exercise_name: exerciseName || gameId,
        source_client: "webui", source_mode: "manual_entry"
      });
      if (!isCurrentEntry()) return;
      if (typeof result?.id !== "string" || !result.id.trim()) throw new Error("Brak potwierdzonego identyfikatora wyniku.");
      writeStage = "complete";
      gameEntryForm.reset();
      const historyComplete = await refreshTraining();
      if (isCurrentEntry()) setMessage("trainingMessage",
        "Sesja i wynik gry zostały zapisane na serwerze." +
        (historyComplete === false ? " Nie udało się odświeżyć wszystkich list historii." : ""));
    } catch (error) {
      if (isCurrentEntry()) {
        if (writeStage === "session" || writeStage === "result") {
          const message = writeStage === "result"
            ? "Sesja została zapisana. Nie potwierdzono zapisu wyniku."
            : "Nie potwierdzono zapisu sesji.";
          await refreshTraining();
          if (isCurrentEntry()) setMessage("trainingMessage", message + " Sprawdź historię przed ponowieniem, aby nie powielić zapisu.");
        } else if (writeStage === "complete") {
          setMessage("trainingMessage", "Zapis potwierdzony, nie udało się odświeżyć historii.");
        } else {
          setMessage("trainingMessage", error.message || "Sprawdź wprowadzone dane.");
        }
      }
    } finally {
      if (isCurrentEntry()) {
        button.disabled = false;
        setManualEntryPending("gameEntryForm", false);
      }
    }
  });

  bindRefreshButton("refreshPatients", refreshPatients);
  bindRefreshButton("refreshMeasurements", refreshMeasurements);
  function bindHistorySearch(id, render) {
    const field = document.getElementById(id);
    if (!field) return;
    field.addEventListener("input", render);
    field.addEventListener("keydown", event => {
      if (event.defaultPrevented || event.key !== "Escape" || event.isComposing ||
          event.altKey || event.ctrlKey || event.metaKey || event.shiftKey || field.disabled || !field.value) return;
      event.preventDefault();
      field.value = "";
      render();
    });
  }
  bindHistorySearch("patientSearch", renderPatientSearch);
  bindHistorySearch("measurementSearch", renderMeasurementHistory);
  document.getElementById("measurementSort")?.addEventListener("change", renderMeasurementHistory);
  bindRefreshButton("refreshTraining", refreshTraining);
  bindHistorySearch("trainingHistorySearch", () => renderTrainingHistory());
  document.getElementById("trainingHistoryOrder")?.addEventListener("change", () => renderTrainingHistory());

  function setApiDiagnosticDetail(detail) {
    const field = document.getElementById("apiDiagnosticDetail");
    if (field) field.textContent = detail;
  }

  function settleApiStatus(label, available, detail) {
    apiStatus.textContent = label;
    setApiDiagnosticDetail(detail);
    apiStatus.classList.remove("status-pending");
    apiStatus.classList.toggle("status-ok", available);
    apiStatus.classList.toggle("status-unavailable", !available);
  }

  const retryApiStatus = document.getElementById("retryApiStatus");
  let apiCheckPending = false;

  async function checkApi({ initial = false } = {}) {
    if (apiCheckPending) return;
    if (!api) {
      retryApiStatus?.setAttribute("aria-disabled", "true");
      const detail = "Nie można załadować klienta API.";
      settleApiStatus("Klient API niedostępny", false, detail);
      document.getElementById("apiSummary").textContent = "API niedostępne";
      document.getElementById("apiSummaryDetail").textContent = detail;
      if (initial && !loginMessage.textContent) setLoginMessage(detail, true);
      return;
    }
    apiCheckPending = true;
    retryApiStatus?.setAttribute("aria-disabled", "true");
    apiStatus.title = "";
    apiStatus.textContent = "Sprawdzanie…";
    setApiDiagnosticDetail("Kontrola dostępności usługi.");
    apiStatus.classList.remove("status-ok");
    apiStatus.classList.remove("status-unavailable");
    apiStatus.classList.add("status-pending");
    document.getElementById("apiSummary").textContent = "Sprawdzanie API…";
    document.getElementById("apiSummaryDetail").textContent = "Kontrola dostępności usługi";
    try {
      const status = await api.getStatus();
      const label = typeof status?.status === "string" ? status.status.trim() : "";
      const ready = ["ready", "ok"].includes(label.toLowerCase());
      if (!ready) {
        settleApiStatus("Gotowość niepotwierdzona", false, "Serwer odpowiada, ale nie zgłasza gotowości.");
        document.getElementById("apiSummary").textContent = "Gotowość API niepotwierdzona";
        document.getElementById("apiSummaryDetail").textContent = "Serwer odpowiada, ale nie zgłasza gotowości.";
        return;
      }
      const detail = "API zgłosiło gotowość.";
      settleApiStatus("Gotowe", true, detail);
      if (loginMessageFromStartupCheck) setLoginMessage("");
      document.getElementById("apiSummary").textContent = "API dostępne";
      document.getElementById("apiSummaryDetail").textContent = detail;
    } catch (error) {
      const status = error?.status;
      const httpError = Number.isInteger(status) && status >= 400 && status <= 599;
      const unreadableReply = Number.isInteger(status) && status >= 200 && status <= 299;
      const timedOut = status === 0 && error?.code === "REQUEST_TIMEOUT";
      const label = httpError ? "Błąd HTTP " + status
        : unreadableReply ? "Odpowiedź API nieczytelna"
          : timedOut ? "Przekroczono czas oczekiwania na API" : "API nieosiągalne";
      const detail = status === 429 ? "Serwer ogranicza liczbę prób. Odczekaj przed ponowieniem kontroli."
        : httpError ? "Serwer odpowiedział, ale kontrola zwróciła błąd HTTP."
          : unreadableReply ? "Serwer odpowiedział, ale nie odczytano stanu usługi."
            : timedOut ? "Kontrola nie zakończyła się w limicie czasu. Można ją ponowić."
              : "Nie potwierdzono połączenia z API.";
      settleApiStatus(label, false, detail);
      document.getElementById("apiSummary").textContent = label;
      document.getElementById("apiSummaryDetail").textContent = detail;
      if (initial && !loginMessage.textContent) {
        setLoginMessage(unreadableReply || timedOut ? detail : "Serwer API jest niedostępny.", true);
      }
    } finally {
      apiCheckPending = false;
      retryApiStatus?.setAttribute("aria-disabled", "false");
      const lastCheck = document.getElementById("apiLastCheckTime");
      if (lastCheck) {
        const observed = new Date();
        lastCheck.setAttribute("datetime", observed.toISOString());
        lastCheck.textContent = "Ostatnia zakończona próba: " + observed.toLocaleString("pl-PL", {
          year: "numeric", month: "2-digit", day: "2-digit",
          hour: "2-digit", minute: "2-digit", second: "2-digit",
        });
        lastCheck.hidden = false;
      }
    }
  }
  retryApiStatus?.addEventListener("click", () => { if (api) void checkApi(); });
  void checkApi({ initial: true });
})();