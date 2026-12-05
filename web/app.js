/**
 * SmartDoor S3 — Production Web App Client
 * Hỗ trợ song song 2 kênh thực tế (không có chế độ giả lập):
 *  1. Mạng nội bộ (LAN ESP32-S3): WebSocket trực tiếp /ws
 *  2. Tên miền Internet (Vercel / HTTPS): Firebase Realtime Database (REST + SSE)
 */

const RING_CIRCUMFERENCE = 2 * Math.PI * 62;

const SVG_LOCKED = `<svg width="34" height="34" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect width="18" height="11" x="3" y="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></svg>`;
const SVG_UNLOCKED = `<svg width="34" height="34" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect width="18" height="11" x="3" y="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 9.9-1"/></svg>`;
const SVG_ALERT = `<svg width="34" height="34" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="m21.73 18-8-14a2 2 0 0 0-3.48 0l-8 14A2 2 0 0 0 4 21h16a2 2 0 0 0 1.73-3Z"/><line x1="12" y1="9" x2="12" y2="13"/><line x1="12" y1="17" x2="12.01" y2="17"/></svg>`;

const SEC_MODE_LABELS = {
    1: "1 lớp (Linh hoạt)",
    2: "2FA: Vân tay + PIN",
    3: "2FA: RFID + PIN",
    4: "2FA: Vân tay + RFID"
};

const state = {
    transport: "local", // "local" (ESP32 WS) | "cloud" (Firebase RTDB)
    connected: false,
    deviceOnline: false,
    lastUptimeSec: null,
    lastUptimeChangedMs: 0,
    lastHeartbeatEpochMs: 0,
    ws: null,
    wsRetryTimer: null,
    fbPollTimer: null,
    fbEventSource: null,
    fbInitialized: false,
    firebaseUrl: "",
    firebaseAuth: "",
    fpJob:   { reqId: 0, active: false, phase: "", message: "", ok: true, timer: null, hideTimer: null, lastKey: "" },
    rfidJob: { reqId: 0, active: false, phase: "", message: "", ok: true, timer: null, hideTimer: null, lastKey: "" },
    settingsDirty: false,
    wifiDirty: false,
    firebaseDirty: false,
    fpIdDirty: false,
    configHoldUntilMs: 0,
    doorUnlocked: false,
    unlockRemainingMs: 0,
    unlockTotalMs: 3000,
    lockoutRemainingMs: 0,
    lockoutTotalMs: 30000,
    wrongAttempts: 0,
    dualActive: false,
    dualPrompt: "",
    dualRemainingMs: 0,
    lcd1: " SMART DOOR S3  ",
    lcd2: "TRANG THAI: KHOA",
    hw: { lcd: false, rc522: false, as608: false, dfplayer: false, keypad: false },
    config: {
        securityMode: 1,
        dualTimeoutSec: 15,
        pinCode: "123456",
        unlockDurationSec: 3,
        maxWrongAttempts: 5,
        wifiSsid: "",
        firebaseUrl: ""
    },
    fingerprints: [],
    rfidCards: [],
    logs: []
};

let confirmResolver = null;
let lastTickMs = Date.now();

/* ===================== Utilities ===================== */
function esc(str) {
    return String(str ?? "")
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/"/g, "&quot;");
}

function showToast(_msg) {
    /* Da tat thong bao toast goc duoi ben phai theo yeu cau */
}

/* Chi ghi DOM khi noi dung thuc su thay doi -> tranh nhay giao dien moi lan poll Firebase */
function setHtml(el, html) {
    if (el && el.__html !== html) {
        el.innerHTML = html;
        el.__html = html;
    }
}

function setText(el, text) {
    if (el && el.textContent !== text) el.textContent = text;
}

function setHidden(el, hidden) {
    if (el && el.hidden !== hidden) el.hidden = hidden;
}

function askConfirm(title, message) {
    return new Promise((resolve) => {
        confirmResolver = resolve;
        document.getElementById("confirmTitle").textContent = title;
        document.getElementById("confirmMessage").textContent = message;
        document.getElementById("confirmBackdrop").hidden = false;
        document.getElementById("confirmOk").focus();
    });
}

function closeConfirm(result) {
    document.getElementById("confirmBackdrop").hidden = true;
    if (confirmResolver) {
        confirmResolver(result);
        confirmResolver = null;
    }
}

function isLocalEspHost() {
    const h = window.location.hostname;
    if (!h) return false;
    return (
        h === "192.168.4.1" ||
        h.startsWith("192.168.") ||
        h.startsWith("10.") ||
        /^172\.(1[6-9]|2\d|3[0-1])\./.test(h) ||
        h.endsWith(".local")
    );
}

function cleanFirebaseUrl(raw) {
    return String(raw || "").trim().replace(/\/+$/, "");
}

function loadSavedFirebaseConfig() {
    const savedUrl = localStorage.getItem("smartdoor_fb_url") || "";
    const savedAuth = localStorage.getItem("smartdoor_fb_auth") || "";
    const defaultUrl = cleanFirebaseUrl(window.SMARTDOOR_FIREBASE_URL || "");
    const defaultAuth = String(window.SMARTDOOR_FIREBASE_AUTH || "").trim();

    state.firebaseUrl = cleanFirebaseUrl(savedUrl || defaultUrl);
    state.firebaseAuth = savedAuth || defaultAuth;
    if (state.firebaseUrl) {
        document.getElementById("firebaseUrlInput").value = state.firebaseUrl;
    }
    if (state.firebaseAuth) {
        document.getElementById("firebaseAuthInput").value = state.firebaseAuth;
    }
}

/* ===================== Theme ===================== */
function initTheme() {
    const saved = localStorage.getItem("smartdoor_s3_theme") || "dark";
    applyTheme(saved);
    document.getElementById("btnThemeToggle").addEventListener("click", () => {
        const next = document.documentElement.getAttribute("data-theme") === "dark" ? "light" : "dark";
        applyTheme(next);
        localStorage.setItem("smartdoor_s3_theme", next);
    });
}

function applyTheme(theme) {
    document.documentElement.setAttribute("data-theme", theme);
    document.getElementById("iconSun").style.display = theme === "dark" ? "block" : "none";
    document.getElementById("iconMoon").style.display = theme === "light" ? "block" : "none";
}

/* ===================== Connection Status UI ===================== */
function setConnectionUi(connected, customText, dotState) {
    state.connected = connected;
    const dot = document.getElementById("connDot");
    const label = document.getElementById("connLabel");
    const mode = dotState || (connected ? "live" : "offline");
    dot.className = `pulse-dot ${mode}`;
    if (connected) {
        label.textContent = customText || (state.transport === "cloud" ? "Cloud trực tuyến" : "Đã kết nối thiết bị");
    } else {
        label.textContent = customText || "Mất kết nối — Đang thử lại...";
    }
}

function isCloudDeviceFresh() {
    if (typeof navigator !== "undefined" && navigator.onLine === false) return false;
    const nowMs = Date.now();
    if (state.lastHeartbeatEpochMs > 0) {
        return Math.abs(nowMs - state.lastHeartbeatEpochMs) <= 35000;
    }
    if (state.lastUptimeChangedMs > 0) {
        return (nowMs - state.lastUptimeChangedMs) <= 35000;
    }
    return false;
}

/* ===================== Transport 1: Local WebSocket (/ws) ===================== */
function connectLocalWebSocket() {
    state.transport = "local";
    const proto = window.location.protocol === "https:" ? "wss:" : "ws:";
    const wsUrl = `${proto}//${window.location.host}/ws`;

    try {
        state.ws = new WebSocket(wsUrl);
        state.ws.onopen = () => {
            state.deviceOnline = true;
            setConnectionUi(true, "Kết nối nội bộ (LAN)");
            sendCmd({ action: "GET_STATE" });
        };
        state.ws.onmessage = (ev) => {
            try { handleLocalWsMessage(JSON.parse(ev.data)); } catch (_) {}
        };
        state.ws.onclose = () => {
            state.deviceOnline = false;
            setConnectionUi(false, "Mất kết nối — Đang thử lại...");
            clearTimeout(state.wsRetryTimer);
            state.wsRetryTimer = setTimeout(connectLocalWebSocket, 3000);
        };
        state.ws.onerror = () => {
            try { state.ws.close(); } catch (_) {}
        };
    } catch (_) {
        setConnectionUi(false);
    }
}

function handleLocalWsMessage(msg) {
    if (msg.type === "FULL_SYNC") {
        if (msg.config) mergeIncomingConfig(msg.config);
        if (Array.isArray(msg.fingerprints)) state.fingerprints = msg.fingerprints;
        if (Array.isArray(msg.rfidCards)) state.rfidCards = msg.rfidCards;
        if (Array.isArray(msg.logs)) state.logs = msg.logs;
        if (msg.hw) state.hw = { ...state.hw, ...msg.hw };

        state.doorUnlocked = Boolean(msg.doorUnlocked);
        state.unlockRemainingMs = Number(msg.unlockRemainingMs || 0);
        state.unlockTotalMs = Math.max(1000, (state.config.unlockDurationSec || 3) * 1000);
        state.lockoutRemainingMs = Number(msg.lockoutRemainingMs || 0);
        state.lockoutTotalMs = 30000;
        state.wrongAttempts = Number(msg.wrongAttempts || 0);
        state.dualActive = Boolean(msg.dualActive);
        state.dualPrompt = msg.dualPrompt || "";
        state.dualRemainingMs = Number(msg.dualRemainingMs || 0);
        if (typeof msg.lcd1 === "string") state.lcd1 = msg.lcd1;
        if (typeof msg.lcd2 === "string") state.lcd2 = msg.lcd2;

        syncSettingsFormFromState();
        renderAll();
    } else if (msg.type === "LCD_UPDATE") {
        state.lcd1 = msg.line1 || "";
        state.lcd2 = msg.line2 || "";
        renderLcd();
    } else if (msg.type === "ACCESS_EVENT") {
        state.logs.unshift({
            time: msg.time || "",
            method: msg.method || "SYSTEM",
            user: msg.user || "",
            valid: Boolean(msg.valid)
        });
        if (state.logs.length > 200) state.logs.pop();
        if (typeof msg.lcd1 === "string") state.lcd1 = msg.lcd1;
        if (typeof msg.lcd2 === "string") state.lcd2 = msg.lcd2;
        showToast(msg.valid ? `Mở khóa thành công (${msg.method})` : `Từ chối truy cập (${msg.method})`);
        renderAll();
    } else if (msg.type === "RFID_JOB_STATUS") {
        if (jobMatches(state.rfidJob, msg)) updateRfidJobFromServer(msg);
    } else if (msg.type === "FP_JOB_STATUS") {
        if (jobMatches(state.fpJob, msg)) updateFpJobFromServer(msg);
    }
}

/* ===================== Transport 2: Firebase Cloud (Vercel / 4G) ===================== */
function fbUrl(subpath) {
    const base = cleanFirebaseUrl(state.firebaseUrl);
    if (!base.startsWith("https://")) return "";
    const qs = state.firebaseAuth ? `?auth=${encodeURIComponent(state.firebaseAuth)}` : "";
    return `${base}/${subpath}.json${qs}`;
}

function applyFirebaseSnapshot(data) {
    if (!data || typeof data !== "object") {
        state.fbInitialized = true;
        state.deviceOnline = false;
        setConnectionUi(true, "Cloud — Chưa có thiết bị", "offline");
        renderAll();
        return;
    }

    if (data.config && typeof data.config === "object") {
        mergeIncomingConfig(data.config);
    }
    state.fingerprints = Array.isArray(data.fingerprints) ? data.fingerprints.filter(Boolean) : [];
    state.rfidCards = Array.isArray(data.rfidCards) ? data.rfidCards.filter(Boolean) : [];

    // Logs trên Firebase là object push-keys -> chuyển thành mảng mới nhất trước
    if (data.logs && typeof data.logs === "object") {
        const entries = Object.entries(data.logs)
            .map(([k, v]) => ({ _key: k, ...(v || {}) }))
            .filter((x) => x.method || x.user || x.time);
        entries.sort((a, b) => (b.ts || 0) - (a.ts || 0) || b._key.localeCompare(a._key));
        state.logs = entries;
    } else {
        state.logs = [];
    }

    if (data.state && typeof data.state === "object") {
        const st = data.state;
        const nowMs = Date.now();
        const serverTsMs = Number(st.serverTs || 0);
        const lastEpoch = Number(st.epochSec || 0);
        const uptimeSec = (st.uptimeSec !== undefined && st.uptimeSec !== null) ? Number(st.uptimeSec) : null;

        if (serverTsMs > 1700000000000) {
            state.lastHeartbeatEpochMs = serverTsMs;
            state.deviceOnline = Math.abs(nowMs - serverTsMs) <= 35000;
        } else if (lastEpoch > 1700000000) {
            state.lastHeartbeatEpochMs = lastEpoch * 1000;
            state.deviceOnline = Math.abs(nowMs - state.lastHeartbeatEpochMs) <= 35000;
        } else {
            state.lastHeartbeatEpochMs = 0;
            if (uptimeSec !== null && !Number.isNaN(uptimeSec)) {
                if (state.lastUptimeSec === null) {
                    /* Lan dau tai trang khi ESP32 chua dong bo NTP: khong tin co online cu,
                       cho den khi thay uptimeSec thay doi (heartbeat 15s) moi xac nhan truc tuyen */
                    state.lastUptimeSec = uptimeSec;
                } else if (uptimeSec !== state.lastUptimeSec) {
                    state.lastUptimeSec = uptimeSec;
                    state.lastUptimeChangedMs = nowMs;
                }
            }
            state.deviceOnline = isCloudDeviceFresh();
        }

        state.doorUnlocked = Boolean(st.doorUnlocked);
        state.unlockRemainingMs = Number(st.unlockRemainingMs || 0);
        state.unlockTotalMs = Math.max(1000, (state.config.unlockDurationSec || 3) * 1000);
        state.lockoutRemainingMs = Number(st.lockoutRemainingMs || 0);
        state.lockoutTotalMs = 30000;
        state.wrongAttempts = Number(st.wrongAttempts || 0);
        state.dualActive = Boolean(st.dualActive);
        state.dualPrompt = st.dualPrompt || "";
        state.dualRemainingMs = Number(st.dualRemainingMs || 0);
        if (typeof st.lcd1 === "string") state.lcd1 = st.lcd1;
        if (typeof st.lcd2 === "string") state.lcd2 = st.lcd2;
        if (st.hw) state.hw = { ...state.hw, ...st.hw };
    }

    if (data.fpJob && state.fpJob.reqId > 0 && Number(data.fpJob.reqId) === state.fpJob.reqId) {
        updateFpJobFromServer(data.fpJob);
    }

    if (data.rfidJob && state.rfidJob.reqId > 0 && Number(data.rfidJob.reqId) === state.rfidJob.reqId) {
        updateRfidJobFromServer(data.rfidJob);
    }

    setConnectionUi(
        true,
        state.deviceOnline ? "Cloud trực tuyến" : "Thiết bị ngoại tuyến",
        state.deviceOnline ? "live" : "offline"
    );
    syncSettingsFormFromState();
    renderAll();
}

/* Single-flight: SSE + poll 3s co the ban nhieu request song song, phan hoi cu ve sau
   se ghi de du lieu moi lam thong bao/danh sach nhay qua lai. Chi cho 1 request chay,
   neu co yeu cau moi trong luc dang chay thi fetch lai 1 lan sau khi xong. */
let fbFetchInFlight = false;
let fbFetchQueued = false;

async function fetchFirebaseOnce() {
    if (fbFetchInFlight) {
        fbFetchQueued = true;
        return;
    }
    const url = fbUrl("smartdoor");
    if (!url) {
        setConnectionUi(false, "Chưa nhập URL Firebase");
        return;
    }
    fbFetchInFlight = true;
    try {
        const res = await fetch(url, { cache: "no-store" });
        if (!res.ok) throw new Error(`HTTP ${res.status}`);
        const data = await res.json();
        applyFirebaseSnapshot(data);
    } catch (_) {
        state.deviceOnline = false;
        setConnectionUi(false, "Mất kết nối mạng", "offline");
        renderLockHero();
        renderKpisAndHealth();
    } finally {
        fbFetchInFlight = false;
        if (fbFetchQueued) {
            fbFetchQueued = false;
            fetchFirebaseOnce();
        }
    }
}

function connectFirebaseCloud() {
    state.transport = "cloud";
    clearInterval(state.fbPollTimer);
    if (state.fbEventSource) {
        try { state.fbEventSource.close(); } catch (_) {}
        state.fbEventSource = null;
    }

    const url = fbUrl("smartdoor");
    if (!url) {
        setConnectionUi(false, "Chưa cấu hình Firebase");
        renderAll();
        return;
    }

    setConnectionUi(false, "Đang kết nối Cloud...");
    fetchFirebaseOnce();

    // SSE Streaming theo thời gian thực của Firebase Realtime Database
    if (typeof EventSource !== "undefined") {
        try {
            const es = new EventSource(url);
            state.fbEventSource = es;
            const onUpdate = () => fetchFirebaseOnce();
            es.addEventListener("put", onUpdate);
            es.addEventListener("patch", onUpdate);
        } catch (_) {}
    }

    // Dự phòng đồng bộ định kỳ 3 giây
    state.fbPollTimer = setInterval(fetchFirebaseOnce, 3000);
}

async function sendFirebaseCommand(payload) {
    const url = fbUrl("smartdoor/command");
    if (!url) {
        showToast("Vui lòng nhập URL Firebase trong tab Cấu hình");
        return false;
    }
    try {
        const cmdId = Date.now();
        const body = JSON.stringify({ ...payload, cmdId });
        const res = await fetch(url, {
            method: "PUT",
            headers: { "Content-Type": "application/json" },
            body
        });
        if (!res.ok) throw new Error(`HTTP ${res.status}`);
        return true;
    } catch (_) {
        showToast("Không gửi được lệnh lên Firebase Cloud");
        return false;
    }
}

/* ===================== Unified Command Sender ===================== */
function sendCmd(payload) {
    if (state.transport === "cloud") {
        if (!state.firebaseUrl) {
            showToast("Chưa cấu hình URL Firebase trong tab Cấu hình");
            return false;
        }
        sendFirebaseCommand(payload);
        return true;
    }

    if (state.connected && state.ws && state.ws.readyState === WebSocket.OPEN) {
        state.ws.send(JSON.stringify(payload));
        return true;
    }
    showToast("Chưa kết nối tới thiết bị, vui lòng kiểm tra mạng Wi-Fi");
    return false;
}

/* ===================== Clean Job UI: Fingerprint & RFID ===================== */
function renderJobBoxes() {
    const fpBox = document.getElementById("fpJobBox");
    const fpSpn = document.getElementById("fpJobSpinner");
    const fpTxt = document.getElementById("fpJobText");
    const fpBtn = document.getElementById("btnEnrollFp");
    const fpCancel = document.getElementById("btnCancelFpJob");
    if (fpBox && fpTxt && fpBtn) {
        if (state.fpJob.message) {
            setHidden(fpBox, false);
            setText(fpTxt, state.fpJob.message);
            setHidden(fpSpn, !state.fpJob.active);
            setHidden(fpCancel, !state.fpJob.active);
        } else {
            setHidden(fpBox, true);
        }
        if (fpBtn.disabled !== state.fpJob.active) fpBtn.disabled = state.fpJob.active;
    }

    const rBox = document.getElementById("rfidJobBox");
    const rSpn = document.getElementById("rfidJobSpinner");
    const rTxt = document.getElementById("rfidJobText");
    const rBtn = document.getElementById("btnScanAddRfid");
    const rCancel = document.getElementById("btnCancelRfidJob");
    if (rBox && rTxt && rBtn) {
        if (state.rfidJob.message) {
            setHidden(rBox, false);
            setText(rTxt, state.rfidJob.message);
            setHidden(rSpn, !state.rfidJob.active);
            setHidden(rCancel, !state.rfidJob.active);
        } else {
            setHidden(rBox, true);
        }
        if (rBtn.disabled !== state.rfidJob.active) rBtn.disabled = state.rfidJob.active;
    }
}

/* Chi nhan trang thai cua dung job dang chay (reqId khop). Job da xong/da huy co reqId = 0
   nen moi ban tin lap lai sau do (WS hoac Firebase) deu bi bo qua -> khong nhay lai. */
function jobMatches(job, srv) {
    if (!srv || job.reqId <= 0) return false;
    if (srv.reqId === undefined || srv.reqId === null) return true;
    return Number(srv.reqId) === job.reqId;
}

function jobKey(srv) {
    return `${srv.phase || ""}|${srv.message || ""}|${srv.done ? 1 : 0}|${srv.ok ? 1 : 0}`;
}

function startJob(job, reqId, message, label) {
    clearTimeout(job.hideTimer);
    job.reqId = reqId;
    job.active = true;
    job.phase = "sending";
    job.message = message;
    job.ok = true;
    job.lastKey = "";
    resetJobWatchdog(job, label, 25000);
    renderJobBoxes();
}

function cancelJob(job) {
    clearTimeout(job.timer);
    clearTimeout(job.hideTimer);
    job.reqId = 0;
    job.active = false;
    job.message = "";
    job.lastKey = "";
    renderJobBoxes();
}

/* Ap dung trang thai job tu ESP32. Tra ve true neu job vua hoan tat. */
function applyJobUpdate(job, srv, label) {
    const key = jobKey(srv);
    if (!srv.done && key === job.lastKey) {
        /* Cung trang thai nhu lan truoc -> chi gia han watchdog, khong ve lai */
        resetJobWatchdog(job, label, 25000);
        return false;
    }
    job.lastKey = key;
    clearTimeout(job.hideTimer);
    job.phase = srv.phase || "";
    job.message = srv.message || job.message;
    job.ok = Boolean(srv.ok);
    if (srv.done) {
        clearTimeout(job.timer);
        job.active = false;
        job.reqId = 0; /* Chi hien thi 1 lan duy nhat, khong lap lai khi poll Firebase */
        job.hideTimer = setTimeout(() => {
            if (!job.active) { job.message = ""; renderJobBoxes(); }
        }, 4000);
    } else {
        job.active = true;
        resetJobWatchdog(job, label, 25000);
    }
    renderJobBoxes();
    return Boolean(srv.done);
}

function resetJobWatchdog(job, label, ms = 25000) {
    clearTimeout(job.timer);
    job.timer = setTimeout(() => {
        if (!job.active) return;
        job.active = false;
        job.ok = false;
        job.message = `${label}: Hết thời gian chờ phản hồi từ ESP32-S3!`;
        showToast(job.message);
        renderJobBoxes();
        clearTimeout(job.hideTimer);
        job.hideTimer = setTimeout(() => {
            if (!job.active) { job.message = ""; renderJobBoxes(); }
        }, 4500);
    }, ms);
}

function updateFpJobFromServer(srv) {
    const job = state.fpJob;
    const finished = applyJobUpdate(job, srv, "Đăng ký vân tay");
    if (finished && job.ok) {
        const nameEl = document.getElementById("fpNameInput");
        if (nameEl) nameEl.value = "";
        state.fpIdDirty = false;
    }
}

function updateRfidJobFromServer(srv) {
    const job = state.rfidJob;
    const finished = applyJobUpdate(job, srv, "Quét thẻ RFID");
    if (finished && job.ok) {
        const nameEl = document.getElementById("rfidScanNameInput");
        if (nameEl) nameEl.value = "";
    }
}

/* ===================== Countdown Ticker ===================== */
function tickTimers() {
    const now = Date.now();
    const dt = now - lastTickMs;
    lastTickMs = now;

    let changed = false;
    if (state.doorUnlocked && state.unlockRemainingMs > 0) {
        state.unlockRemainingMs = Math.max(0, state.unlockRemainingMs - dt);
        changed = true;
    }
    if (state.lockoutRemainingMs > 0) {
        state.lockoutRemainingMs = Math.max(0, state.lockoutRemainingMs - dt);
        changed = true;
    }
    if (state.dualActive && state.dualRemainingMs > 0) {
        state.dualRemainingMs = Math.max(0, state.dualRemainingMs - dt);
        changed = true;
    }
    if (changed) renderLockHero();

    if (state.transport === "cloud" && state.deviceOnline && !isCloudDeviceFresh()) {
        state.deviceOnline = false;
        setConnectionUi(true, "Thiết bị ngoại tuyến", "offline");
        renderLockHero();
        renderKpisAndHealth();
    }
}

/* ===================== Render Functions ===================== */
function renderLcd() {
    document.getElementById("lcdLine1").textContent = (state.lcd1 || "").padEnd(16, " ").slice(0, 16);
    document.getElementById("lcdLine2").textContent = (state.lcd2 || "").padEnd(16, " ").slice(0, 16);
}

function renderLockHero() {
    const orbit = document.getElementById("lockOrbit");
    const ring = document.getElementById("ringProgress");
    const glyph = document.getElementById("lockGlyph");
    const headline = document.getElementById("doorStateHeadline");
    const desc = document.getElementById("doorStateDesc");
    const btnUnlock = document.getElementById("btnRemoteUnlock");
    const btnLock = document.getElementById("btnForceLock");
    const alertBadge = document.getElementById("systemAlertBadge");
    const dualBanner = document.getElementById("dualBanner");

    orbit.classList.remove("is-locked", "is-unlocked", "is-lockout");

    if (state.lockoutRemainingMs > 0) {
        const sec = Math.ceil(state.lockoutRemainingMs / 1000);
        const ratio = state.lockoutRemainingMs / Math.max(1000, state.lockoutTotalMs);
        orbit.classList.add("is-lockout");
        ring.style.strokeDashoffset = String(RING_CIRCUMFERENCE * (1 - ratio));
        setHtml(glyph, SVG_ALERT);
        headline.textContent = `TẠM KHÓA (${sec}s)`;
        desc.textContent = "Phát hiện nhập sai quá số lần cho phép";
        btnUnlock.disabled = false;
        btnLock.hidden = true;
        alertBadge.className = "badge badge-rose";
        setHtml(alertBadge, `<span class="badge-dot"></span><span>Tạm khóa an ninh (${sec}s)</span>`);
    } else if (state.doorUnlocked) {
        const sec = Math.ceil(state.unlockRemainingMs / 1000);
        const ratio = state.unlockRemainingMs / Math.max(1000, state.unlockTotalMs);
        orbit.classList.add("is-unlocked");
        ring.style.strokeDashoffset = String(RING_CIRCUMFERENCE * (1 - ratio));
        setHtml(glyph, SVG_UNLOCKED);
        headline.textContent = "CHỐT ĐANG MỞ";
        desc.textContent = sec > 0 ? `Tự động khóa lại sau ${sec} giây` : "Chốt khóa đang được mở";
        btnUnlock.disabled = true;
        btnLock.hidden = false;
        alertBadge.className = "badge badge-emerald";
        setHtml(alertBadge, `<span class="badge-dot"></span><span>Đang mở khóa</span>`);
    } else {
        orbit.classList.add("is-locked");
        ring.style.strokeDashoffset = String(RING_CIRCUMFERENCE);
        setHtml(glyph, SVG_LOCKED);
        headline.textContent = "CHỐT ĐANG KHÓA";
        desc.textContent = "Chốt khóa đang ở trạng thái an toàn";
        btnUnlock.disabled = false;
        btnLock.hidden = true;
        if (!state.connected) {
            alertBadge.className = "badge badge-slate";
            setHtml(alertBadge, `<span class="badge-dot"></span><span>Chưa kết nối</span>`);
        } else if (!state.deviceOnline) {
            alertBadge.className = "badge badge-rose";
            setHtml(alertBadge, `<span class="badge-dot"></span><span>Thiết bị ngoại tuyến</span>`);
        } else {
            alertBadge.className = state.dualActive ? "badge badge-amber" : "badge badge-emerald";
            setHtml(alertBadge, state.dualActive
                ? `<span class="badge-dot"></span><span>Đang chờ 2FA bước 2</span>`
                : `<span class="badge-dot"></span><span>Hệ thống an toàn</span>`);
        }
    }

    if (state.dualActive) {
        const dSec = Math.ceil(state.dualRemainingMs / 1000);
        dualBanner.hidden = false;
        document.getElementById("dualBannerText").textContent =
            `Chờ bước 2: ${state.dualPrompt || "Hoàn tất xác thực"} (${dSec}s)`;
    } else {
        dualBanner.hidden = true;
    }

    document.getElementById("kpiDoorState").textContent = state.doorUnlocked ? "Đang mở" : "Đang khóa";
}

function methodBadge(method) {
    const map = {
        FINGERPRINT: ["badge-sky", "Vân tay"],
        RFID: ["badge-emerald", "RFID"],
        KEYPAD: ["badge-amber", "PIN"],
        "2FA": ["badge-emerald", "2FA"],
        WEB: ["badge-slate", "Web App"]
    };
    const [cls, label] = map[method] || ["badge-slate", esc(method)];
    return `<span class="badge ${cls}">${label}</span>`;
}

function resultBadge(valid) {
    return valid
        ? `<span class="badge badge-emerald">Hợp lệ</span>`
        : `<span class="badge badge-rose">Từ chối</span>`;
}

function renderLogs() {
    const recentBody = document.getElementById("recentLogsBody");
    const fullBody = document.getElementById("fullLogsBody");
    const q = (document.getElementById("logSearchInput").value || "").trim().toLowerCase();
    const fMethod = document.getElementById("filterMethod").value;
    const fStatus = document.getElementById("filterStatus").value;

    document.getElementById("logCountBadge").textContent = String(state.logs.length);

    if (state.logs.length === 0) {
        setHtml(recentBody, `<tr><td colspan="4" class="empty-cell">Chưa có lịch sử ra vào</td></tr>`);
        document.getElementById("lastEventSummary").textContent = state.connected ? "Hệ thống sẵn sàng" : "Đang chờ kết nối";
        document.getElementById("lastEventTime").textContent = "—";
    } else {
        setHtml(recentBody, state.logs.slice(0, 5).map((l) => `
            <tr>
                <td class="mono-muted">${esc(l.time)}</td>
                <td>${methodBadge(l.method)}</td>
                <td>${esc(l.user)}</td>
                <td>${resultBadge(l.valid)}</td>
            </tr>
        `).join(""));

        const latest = state.logs[0];
        document.getElementById("lastEventSummary").textContent = `${latest.method}: ${latest.user}`;
        document.getElementById("lastEventTime").textContent = latest.time;
    }

    const filtered = state.logs.filter((l) => {
        if (fMethod !== "ALL" && l.method !== fMethod) return false;
        if (fStatus === "VALID" && !l.valid) return false;
        if (fStatus === "INVALID" && l.valid) return false;
        if (q && !(`${l.user} ${l.method} ${l.time}`).toLowerCase().includes(q)) return false;
        return true;
    });

    if (filtered.length === 0) {
        setHtml(fullBody, `<tr><td colspan="5" class="empty-cell">Không tìm thấy bản ghi phù hợp</td></tr>`);
    } else {
        setHtml(fullBody, filtered.map((l, idx) => `
            <tr>
                <td class="mono-muted">${idx + 1}</td>
                <td class="mono-muted">${esc(l.time)}</td>
                <td>${methodBadge(l.method)}</td>
                <td>${esc(l.user)}</td>
                <td>${resultBadge(l.valid)}</td>
            </tr>
        `).join(""));
    }
}

function renderUsers() {
    const fpWrap = document.getElementById("fpListContainer");
    const rfidWrap = document.getElementById("rfidListContainer");

    if (state.fingerprints.length === 0) {
        setHtml(fpWrap, `<div class="empty-cell">Chưa có vân tay nào được đăng ký</div>`);
    } else {
        setHtml(fpWrap, state.fingerprints.map((f) => `
            <div class="entity-item">
                <div class="entity-meta">
                    <div class="entity-title">
                        <span class="mono-pill">ID #${esc(f.id)}</span>
                        <span>${esc(f.name)}</span>
                    </div>
                    <div class="entity-sub">Đăng ký: ${esc(f.addedAt || "—")}</div>
                </div>
                <button class="btn btn-danger-soft btn-sm" type="button" data-del-fp="${esc(f.id)}">Xóa</button>
            </div>
        `).join(""));
    }

    if (state.rfidCards.length === 0) {
        setHtml(rfidWrap, `<div class="empty-cell">Chưa có thẻ RFID nào được lưu</div>`);
    } else {
        setHtml(rfidWrap, state.rfidCards.map((c) => `
            <div class="entity-item">
                <div class="entity-meta">
                    <div class="entity-title">
                        <span class="mono-pill">${esc(c.uid)}</span>
                        <span>${esc(c.name)}</span>
                    </div>
                    <div class="entity-sub">Thêm lúc: ${esc(c.addedAt || "—")}</div>
                </div>
                <button class="btn btn-danger-soft btn-sm" type="button" data-del-rfid="${esc(c.uid)}">Xóa</button>
            </div>
        `).join(""));
    }

    const usedIds = new Set(state.fingerprints.map((f) => Number(f.id)));
    let nextId = 1;
    while (usedIds.has(nextId) && nextId < 162) nextId++;
    const idInput = document.getElementById("fpIdInput");
    if (!state.fpIdDirty && document.activeElement !== idInput) idInput.value = String(nextId);
    renderJobBoxes();
}

function mergeIncomingConfig(incoming) {
    if (!incoming || typeof incoming !== "object") return;
    const now = Date.now();
    const holdSecurity = now < state.configHoldUntilMs;

    if (!holdSecurity) {
        if (typeof incoming.securityMode === "number") state.config.securityMode = incoming.securityMode;
        if (typeof incoming.dualTimeoutSec === "number") state.config.dualTimeoutSec = incoming.dualTimeoutSec;
        if (typeof incoming.pinCode === "string") state.config.pinCode = incoming.pinCode;
        if (typeof incoming.unlockDurationSec === "number") state.config.unlockDurationSec = incoming.unlockDurationSec;
        if (typeof incoming.maxWrongAttempts === "number") state.config.maxWrongAttempts = incoming.maxWrongAttempts;
    } else if (
        incoming.securityMode === state.config.securityMode &&
        incoming.pinCode === state.config.pinCode &&
        incoming.unlockDurationSec === state.config.unlockDurationSec &&
        incoming.dualTimeoutSec === state.config.dualTimeoutSec &&
        incoming.maxWrongAttempts === state.config.maxWrongAttempts
    ) {
        /* ESP32 đã xác nhận đồng bộ xong cấu hình mới -> thả khóa giữ sớm */
        state.configHoldUntilMs = 0;
    }

    if (typeof incoming.wifiSsid === "string") state.config.wifiSsid = incoming.wifiSsid;
    if (typeof incoming.firebaseUrl === "string") state.config.firebaseUrl = incoming.firebaseUrl;
}

function renderKpisAndHealth() {
    const validCnt = state.logs.filter((l) => l.valid).length;
    const invalidCnt = state.logs.filter((l) => !l.valid).length;

    document.getElementById("kpiValidCount").textContent = String(validCnt);
    document.getElementById("kpiInvalidCount").textContent = String(invalidCnt);
    document.getElementById("kpiWrongStreak").textContent = `Sai liên tiếp: ${state.wrongAttempts} / ${state.config.maxWrongAttempts}`;
    document.getElementById("kpiSecMode").textContent = `Chế độ: ${SEC_MODE_LABELS[state.config.securityMode] || "1 lớp"}`;
    document.getElementById("kpiFpCount").textContent = String(state.fingerprints.length);
    document.getElementById("kpiRfidCount").textContent = String(state.rfidCards.length);

    document.querySelectorAll("#hwHealthBar .hw-chip").forEach((chip) => {
        const key = chip.dataset.hw;
        chip.classList.toggle("ok", state.deviceOnline && state.hw[key] === true);
        chip.classList.toggle("err", state.deviceOnline && state.hw[key] === false);
    });
}

function updateSaveSettingsBtnUi() {
    const btn = document.querySelector('#formSettings button[type="submit"]');
    if (!btn) return;
    btn.textContent = state.settingsDirty ? "Lưu cấu hình bảo mật (Chưa lưu)" : "Lưu cấu hình bảo mật";
}

function syncSettingsFormFromState(force = false) {
    const activeEl = document.activeElement;
    const now = Date.now();
    const lockSecurityForm = !force && (state.settingsDirty || now < state.configHoldUntilMs);

    if (!lockSecurityForm) {
        const r = document.querySelector(`input[name="securityMode"][value="${state.config.securityMode}"]`);
        if (r) r.checked = true;

        const pinEl = document.getElementById("settingPinCode");
        if (activeEl !== pinEl) pinEl.value = state.config.pinCode || "123456";

        const unlockEl = document.getElementById("settingUnlockSec");
        if (activeEl !== unlockEl) unlockEl.value = state.config.unlockDurationSec || 3;

        const dualEl = document.getElementById("settingDualTimeout");
        if (activeEl !== dualEl) dualEl.value = state.config.dualTimeoutSec || 15;

        const wrongEl = document.getElementById("settingMaxWrong");
        if (activeEl !== wrongEl) wrongEl.value = state.config.maxWrongAttempts || 5;
    }

    const ssidEl = document.getElementById("wifiSsidInput");
    if (ssidEl && !state.wifiDirty && activeEl !== ssidEl && state.config.wifiSsid) {
        ssidEl.value = state.config.wifiSsid;
    }

    const fbEl = document.getElementById("firebaseUrlInput");
    if (fbEl && !state.firebaseDirty && activeEl !== fbEl && state.config.firebaseUrl) {
        fbEl.value = state.config.firebaseUrl;
    }

    updateSaveSettingsBtnUi();
}

function renderAll() {
    renderLockHero();
    renderLcd();
    renderKpisAndHealth();
    renderLogs();
    renderUsers();
}

/* ===================== Navigation & Events ===================== */
function switchTab(tabId) {
    document.querySelectorAll(".tab-btn").forEach((b) => {
        const active = b.dataset.tab === tabId;
        b.classList.toggle("active", active);
        b.setAttribute("aria-selected", String(active));
    });
    document.querySelectorAll(".tab-panel").forEach((p) => {
        const active = p.id === tabId;
        p.classList.toggle("active", active);
        p.hidden = !active;
    });
}

function exportCsv() {
    const rows = [["STT", "Thoi_gian", "Phuong_thuc", "Chi_tiet", "Ket_qua"]];
    state.logs.forEach((l, i) => {
        rows.push([
            i + 1,
            l.time,
            l.method,
            `"${String(l.user).replace(/"/g, '""')}"`,
            l.valid ? "Hop le" : "Tu choi"
        ]);
    });
    const csv = "\uFEFF" + rows.map((r) => r.join(",")).join("\r\n");
    const blob = new Blob([csv], { type: "text/csv;charset=utf-8;" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = `smartdoor_logs_${Date.now()}.csv`;
    a.click();
    URL.revokeObjectURL(url);
    showToast("Đã xuất file nhật ký CSV");
}

function bindEvents() {
    document.querySelectorAll(".tab-btn").forEach((b) =>
        b.addEventListener("click", () => switchTab(b.dataset.tab))
    );
    document.querySelectorAll("[data-jump]").forEach((b) =>
        b.addEventListener("click", () => switchTab(b.dataset.jump))
    );

    document.getElementById("confirmCancel").addEventListener("click", () => closeConfirm(false));
    document.getElementById("confirmOk").addEventListener("click", () => closeConfirm(true));
    document.addEventListener("keydown", (e) => {
        if (e.key === "Escape") closeConfirm(false);
    });

    document.getElementById("btnRemoteUnlock").addEventListener("click", () => {
        if (sendCmd({ action: "REMOTE_UNLOCK" }) && state.transport === "cloud") {
            showToast("Đã gửi lệnh mở khóa qua Cloud...");
        }
    });

    document.getElementById("btnForceLock").addEventListener("click", () => {
        if (sendCmd({ action: "FORCE_LOCK" }) && state.transport === "cloud") {
            showToast("Đã gửi lệnh khóa ngay qua Cloud...");
        }
    });

    document.getElementById("logSearchInput").addEventListener("input", renderLogs);
    document.getElementById("filterMethod").addEventListener("change", renderLogs);
    document.getElementById("filterStatus").addEventListener("change", renderLogs);
    document.getElementById("btnExportCsv").addEventListener("click", exportCsv);

    document.getElementById("btnClearLogs").addEventListener("click", async () => {
        const ok = await askConfirm("Xóa toàn bộ nhật ký?", "Toàn bộ lịch sử ra vào trên thiết bị và Cloud sẽ bị xóa.");
        if (!ok) return;
        if (state.transport === "cloud") {
            const logsUrl = fbUrl("smartdoor/logs");
            if (logsUrl) {
                try { await fetch(logsUrl, { method: "DELETE" }); } catch (_) {}
            }
        }
        sendCmd({ action: "CLEAR_LOGS" });
        state.logs = [];
        renderLogs();
        renderKpisAndHealth();
        showToast("Đã xóa toàn bộ nhật ký");
    });

    document.getElementById("fpIdInput").addEventListener("input", () => {
        state.fpIdDirty = true;
    });

    document.getElementById("formAddFingerprint").addEventListener("submit", (e) => {
        e.preventDefault();
        if (state.fpJob.active) return;
        const fpId = parseInt(document.getElementById("fpIdInput").value, 10) || 0;
        const name = document.getElementById("fpNameInput").value.trim();
        if (!name || fpId < 0 || fpId > 162) return;
        if (fpId > 0 && state.fingerprints.some((f) => Number(f.id) === fpId)) {
            showToast(`ID vân tay #${fpId} đã tồn tại — hãy chọn ID khác`);
            return;
        }
        const reqId = Date.now();
        if (sendCmd({ action: "ENROLL_FP", reqId, fpId, name })) {
            startJob(state.fpJob, reqId, "Đang gửi lệnh đăng ký vân tay tới ESP32-S3...", "Đăng ký vân tay");
        }
    });

    document.getElementById("btnCancelFpJob").addEventListener("click", () => {
        cancelJob(state.fpJob);
        sendCmd({ action: "CANCEL_JOB" });
        showToast("Đã gửi lệnh hủy đăng ký vân tay");
    });

    document.getElementById("fpListContainer").addEventListener("click", async (e) => {
        const btn = e.target.closest("[data-del-fp]");
        if (!btn) return;
        const fpId = parseInt(btn.dataset.delFp, 10);
        const ok = await askConfirm(`Xóa vân tay ID #${fpId}?`, "Mẫu vân tay này sẽ bị xóa khỏi cảm biến AS608 và danh sách.");
        if (!ok) return;
        sendCmd({ action: "DELETE_FP", fpId });
        showToast(`Đã gửi lệnh xóa vân tay ID #${fpId}`);
    });

    document.getElementById("formScanAddRfid").addEventListener("submit", (e) => {
        e.preventDefault();
        if (state.rfidJob.active) return;
        const name = document.getElementById("rfidScanNameInput").value.trim();
        const reqId = Date.now();
        if (sendCmd({ action: "SCAN_ADD_RFID", reqId, name })) {
            startJob(state.rfidJob, reqId, "Đang kích hoạt đầu đọc RC522 — chờ 1s rồi đưa thẻ lại gần...", "Quét thẻ RFID");
        }
    });

    document.getElementById("btnCancelRfidJob").addEventListener("click", () => {
        cancelJob(state.rfidJob);
        sendCmd({ action: "CANCEL_JOB" });
        showToast("Đã gửi lệnh hủy quét thẻ RFID");
    });

    document.getElementById("rfidListContainer").addEventListener("click", async (e) => {
        const btn = e.target.closest("[data-del-rfid]");
        if (!btn) return;
        const uid = btn.dataset.delRfid;
        const ok = await askConfirm(`Xóa thẻ RFID ${uid}?`, "Thẻ này sẽ không còn mở được khóa nữa.");
        if (!ok) return;
        sendCmd({ action: "DELETE_RFID", uid });
        showToast(`Đã gửi lệnh xóa thẻ ${uid}`);
    });

    document.getElementById("btnTogglePin").addEventListener("click", () => {
        const inp = document.getElementById("settingPinCode");
        const showing = inp.type === "text";
        inp.type = showing ? "password" : "text";
        document.getElementById("btnTogglePin").textContent = showing ? "Hiện" : "Ẩn";
    });

    function markSettingsDirty() {
        state.settingsDirty = true;
        updateSaveSettingsBtnUi();
    }

    document.querySelectorAll('input[name="securityMode"]').forEach((radio) => {
        radio.addEventListener("change", markSettingsDirty);
    });
    ["settingPinCode", "settingUnlockSec", "settingDualTimeout", "settingMaxWrong"].forEach((id) => {
        const el = document.getElementById(id);
        if (el) {
            el.addEventListener("input", markSettingsDirty);
            el.addEventListener("change", markSettingsDirty);
        }
    });

    function pushSecurityConfig() {
        const checked = document.querySelector('input[name="securityMode"]:checked');
        const pin = document.getElementById("settingPinCode").value.trim();
        if (!/^\d{4,8}$/.test(pin)) {
            showToast("Mã PIN phải gồm 4 đến 8 chữ số (0–9)");
            return false;
        }
        const nextSecurity = {
            securityMode: checked ? parseInt(checked.value, 10) : 1,
            pinCode: pin,
            unlockDurationSec: Math.max(1, Math.min(10, parseInt(document.getElementById("settingUnlockSec").value, 10) || 3)),
            dualTimeoutSec: Math.max(5, Math.min(60, parseInt(document.getElementById("settingDualTimeout").value, 10) || 15)),
            maxWrongAttempts: Math.max(3, Math.min(10, parseInt(document.getElementById("settingMaxWrong").value, 10) || 5))
        };
        state.config = { ...state.config, ...nextSecurity };
        state.settingsDirty = false;
        state.configHoldUntilMs = Date.now() + 5000;
        updateSaveSettingsBtnUi();
        renderKpisAndHealth();
        return sendCmd({ action: "SAVE_CONFIG", config: nextSecurity });
    }

    document.getElementById("formSettings").addEventListener("submit", (e) => {
        e.preventDefault();
        if (pushSecurityConfig()) showToast("Đã lưu cấu hình bảo mật");
    });

    document.getElementById("wifiSsidInput").addEventListener("input", () => {
        state.wifiDirty = true;
    });

    /* ===================== Kết nối ESP qua BLE & gửi Wi-Fi (Web Bluetooth) ===================== */
    const BLE_SERVICE = "5d1c0001-8f6a-4b7e-9c3a-5e11d00d0001";
    const BLE_RX_CHAR = "5d1c0002-8f6a-4b7e-9c3a-5e11d00d0001";
    const BLE_STATUS_CHAR = "5d1c0003-8f6a-4b7e-9c3a-5e11d00d0001";

    const BLE_STATUS_TEXT = {
        SAVED: "Thiết bị đã nhận Wi-Fi, đang kết nối...",
        "ERR:PIN": "Sai mã PIN.",
        "ERR:FMT": "Dữ liệu không hợp lệ (SSID 1–32 ký tự, mật khẩu để trống hoặc 8–64 ký tự).",
        "ERR:LOCK": "Nhập sai PIN quá nhiều lần, thử lại sau 30 giây."
    };

    const BLE_BADGES = {
        idle: ["badge badge-slate", "Chưa kết nối"],
        connecting: ["badge badge-amber", "Đang kết nối"],
        connected: ["badge badge-emerald", "Đã kết nối"],
        error: ["badge badge-rose", "Lỗi kết nối"]
    };

    const ble = { device: null, rx: null };
    const $ = (id) => document.getElementById(id);

    function setBleStatus(text, kind) {
        const el = $("bleStatus");
        el.textContent = text || "";
        el.dataset.kind = kind || "info";
    }

    /* stateName: idle | connecting | connected | error */
    function setBleUi(stateName, name, sub) {
        const connected = stateName === "connected";
        $("bleDeviceBox").dataset.state = stateName;
        $("bleDeviceName").textContent = name;
        $("bleDevice").textContent = sub;
        const [cls, label] = BLE_BADGES[stateName];
        $("bleBadge").className = cls;
        $("bleBadge").innerHTML = '<span class="badge-dot"></span><span></span>';
        $("bleBadge").lastChild.textContent = label;
        $("wifiFields").disabled = !connected;
        $("formWifi").classList.toggle("is-locked", !connected);
        $("bleStep1").classList.toggle("is-done", connected);
        $("btnBleScan").hidden = connected;
        $("btnBleScan").disabled = stateName === "connecting";
        $("btnBleDisconnect").hidden = !connected;
        $("bleShowAll").disabled = connected || stateName === "connecting";
    }

    function describeBleStatus(msg) {
        if (BLE_STATUS_TEXT[msg]) return { text: BLE_STATUS_TEXT[msg], kind: msg === "SAVED" ? "info" : "err" };
        if (msg.startsWith("OK:")) return { text: `Kết nối Wi-Fi thành công. IP thiết bị: ${msg.slice(3)}`, kind: "ok" };
        if (msg.startsWith("FAIL:")) return { text: "Chưa kết nối được Wi-Fi (sai mật khẩu hoặc ngoài vùng phủ sóng), thiết bị sẽ tự thử lại...", kind: "err" };
        return { text: msg, kind: "info" };
    }

    function onBleDisconnected() {
        ble.rx = null;
        ble.device = null;
        setBleUi("idle", "Chưa chọn thiết bị", "Đã ngắt kết nối. Giữ phím # 3 giây trên thiết bị để bật lại BLE, rồi bấm “Quét BLE”.");
    }

    async function bleScanAndConnect() {
        if (!navigator.bluetooth) {
            throw new Error("Trình duyệt không hỗ trợ Web Bluetooth. Hãy dùng Chrome/Edge trên máy tính hoặc Android.");
        }
        const options = $("bleShowAll").checked
            ? { acceptAllDevices: true, optionalServices: [BLE_SERVICE] }
            : { filters: [{ services: [BLE_SERVICE] }, { namePrefix: "SmartDoor" }], optionalServices: [BLE_SERVICE] };
        /* Trình duyệt tự hiện hộp thoại liệt kê thiết bị BLE ở gần để người dùng chọn */
        const device = await navigator.bluetooth.requestDevice(options);
        setBleUi("connecting", device.name || "Thiết bị BLE", "Đang kết nối...");
        device.addEventListener("gattserverdisconnected", onBleDisconnected);
        try {
            const server = await device.gatt.connect();
            const service = await server.getPrimaryService(BLE_SERVICE);
            ble.rx = await service.getCharacteristic(BLE_RX_CHAR);
            const status = await service.getCharacteristic(BLE_STATUS_CHAR);
            status.addEventListener("characteristicvaluechanged", (ev) => {
                const info = describeBleStatus(new TextDecoder().decode(ev.target.value));
                setBleStatus(info.text, info.kind);
            });
            await status.startNotifications();
            ble.device = device;
            setBleUi("connected", device.name || "SmartDoor-S3", "Đã kết nối, sẵn sàng gửi Wi-Fi.");
            setBleStatus("Nhập tên Wi-Fi, mật khẩu và PIN của thiết bị rồi bấm Gửi.", "info");
        } catch (err) {
            device.removeEventListener("gattserverdisconnected", onBleDisconnected);
            if (device.gatt.connected) device.gatt.disconnect();
            if (err && err.name === "NotFoundError") {
                throw new Error("Thiết bị này không phải SmartDoor-S3 (không có dịch vụ cấp Wi-Fi). Hãy chọn lại.");
            }
            throw err;
        }
    }

    async function bleSendWifi(ssid, password, pin) {
        if (!ble.rx) throw new Error("Chưa kết nối BLE.");
        /* JSON kết thúc bằng '\n', cắt mảnh 20 byte (MTU mặc định của BLE) */
        const bytes = new TextEncoder().encode(JSON.stringify({ ssid, pass: password, pin }) + "\n");
        for (let i = 0; i < bytes.length; i += 20) {
            await ble.rx.writeValueWithResponse(bytes.slice(i, i + 20));
        }
    }

    $("btnBleScan").addEventListener("click", async () => {
        try {
            await bleScanAndConnect();
        } catch (err) {
            if (err && err.name === "NotFoundError") setBleUi("idle", "Chưa chọn thiết bị", "Đã hủy chọn thiết bị BLE.");
            else setBleUi("error", "Chưa kết nối", err && err.message ? err.message : String(err));
        }
    });

    $("btnBleDisconnect").addEventListener("click", () => {
        if (ble.device && ble.device.gatt.connected) ble.device.gatt.disconnect();
        else onBleDisconnected();
    });

    $("btnTogglePass").addEventListener("click", () => {
        const input = $("wifiPassInput");
        const show = input.type === "password";
        input.type = show ? "text" : "password";
        $("btnTogglePass").textContent = show ? "Ẩn" : "Hiện";
    });

    $("formWifi").addEventListener("submit", async (e) => {
        e.preventDefault();
        const ssid = $("wifiSsidInput").value.trim();
        const password = $("wifiPassInput").value;
        const pin = $("wifiPinInput").value;
        if (!ssid) {
            setBleStatus("Vui lòng nhập tên Wi-Fi (SSID).", "err");
            return;
        }
        const btn = $("btnBleSend");
        btn.disabled = true;
        btn.textContent = "Đang gửi...";
        try {
            setBleStatus("Đang gửi Wi-Fi qua BLE...", "info");
            await bleSendWifi(ssid, password, pin);
            state.wifiDirty = false;
            $("wifiPassInput").value = "";
            $("wifiPinInput").value = "";
        } catch (err) {
            setBleStatus(`Lỗi BLE: ${err && err.message ? err.message : err}`, "err");
        } finally {
            btn.disabled = false;
            btn.textContent = "Gửi Wi-Fi tới thiết bị";
        }
    });

    document.getElementById("firebaseUrlInput").addEventListener("input", () => {
        state.firebaseDirty = true;
    });

    document.getElementById("formFirebase").addEventListener("submit", (e) => {
        e.preventDefault();
        const url = cleanFirebaseUrl(document.getElementById("firebaseUrlInput").value);
        const auth = document.getElementById("firebaseAuthInput").value.trim();
        if (!url.startsWith("https://")) {
            showToast("URL Firebase phải bắt đầu bằng https://");
            return;
        }
        state.firebaseDirty = false;
        state.firebaseUrl = url;
        state.firebaseAuth = auth;
        localStorage.setItem("smartdoor_fb_url", url);
        localStorage.setItem("smartdoor_fb_auth", auth);

        if (state.transport === "local") {
            if (sendCmd({ action: "SAVE_FIREBASE", firebaseUrl: url, firebaseAuth: auth })) {
                showToast("Đã lưu cấu hình Firebase lên ESP32-S3");
            }
        } else {
            state.fbInitialized = false;
            connectFirebaseCloud();
            showToast("Đang kết nối tới Firebase Cloud...");
        }
    });

    window.addEventListener("offline", () => {
        state.deviceOnline = false;
        setConnectionUi(false, "Mất kết nối mạng", "offline");
        renderLockHero();
        renderKpisAndHealth();
    });

    window.addEventListener("online", () => {
        if (state.transport === "cloud") {
            fetchFirebaseOnce();
        }
    });
}

/* ===================== Bootstrap ===================== */
document.addEventListener("DOMContentLoaded", () => {
    initTheme();
    loadSavedFirebaseConfig();
    syncSettingsFormFromState();
    bindEvents();
    renderAll();

    if (isLocalEspHost()) {
        connectLocalWebSocket();
    } else {
        connectFirebaseCloud();
    }
    setInterval(tickTimers, 250);
});
