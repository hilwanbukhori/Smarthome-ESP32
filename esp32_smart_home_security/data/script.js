const els = {
  conn: document.getElementById("conn"),
  connDot: document.getElementById("connDot"),
  connLabel: document.getElementById("connLabel"),
  lastUpdate: document.getElementById("lastUpdate"),

  statusRing: document.getElementById("statusRing"),
  ringProgress: document.getElementById("ringProgress"),
  ringLabel: document.getElementById("ringLabel"),
  ringSub: document.getElementById("ringSub"),

  armedToggle: document.getElementById("armedToggle"),
  alarmResetBtn: document.getElementById("alarmResetBtn"),

  temperature: document.getElementById("temperature"),
  humidity: document.getElementById("humidity"),
  lightLevel: document.getElementById("lightLevel"),
  motionPill: document.getElementById("motionPill"),

  ledPill: document.getElementById("ledPill"),
  buzzerPill: document.getElementById("buzzerPill"),
  lcdLine1: document.getElementById("lcdLine1"),
  lcdLine2: document.getElementById("lcdLine2"),

  autoLampToggle: document.getElementById("autoLampToggle"),
  thresholdSlider: document.getElementById("thresholdSlider"),
  thresholdValue: document.getElementById("thresholdValue"),
  manualLampBtn: document.getElementById("manualLampBtn"),
  lampPill: document.getElementById("lampPill"),

  lockBtn: document.getElementById("lockBtn"),
  unlockBtn: document.getElementById("unlockBtn"),
  lockPill: document.getElementById("lockPill"),

  tempChart: document.getElementById("tempChart"),
  lightChart: document.getElementById("lightChart"),
};

const RING_CIRCUMFERENCE = 389.6; // 2 * PI * r(62)
const controlButtons = [
  els.alarmResetBtn,
  els.manualLampBtn,
  els.lockBtn,
  els.unlockBtn,
];

let sliderDirty = false; // true while user is dragging, so polling doesn't fight the drag
let sliderDebounce = null;

// ---------- Networking ----------
async function apiGet(path) {
  const res = await fetch(path);
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  return res.json();
}

function setConnected(isOnline) {
  els.conn.classList.toggle("online", isOnline);
  els.conn.classList.toggle("offline", !isOnline);
  els.connLabel.textContent = isOnline ? "Terhubung" : "Terputus";
  controlButtons.forEach((btn) => (btn.disabled = !isOnline));
  els.armedToggle.disabled = !isOnline;
  els.autoLampToggle.disabled = !isOnline;
  els.thresholdSlider.disabled = !isOnline;
}

// ---------- Render ----------
function renderStatus(data) {
  els.temperature.textContent = `${data.temperature.toFixed(1)} °C`;
  els.humidity.textContent = `${data.humidity.toFixed(0)} %`;
  els.lightLevel.textContent = `${data.lightLevel}`;

  els.motionPill.textContent = data.motionDetected ? "Gerakan terdeteksi" : "Aman";
  els.motionPill.className = `pill ${data.motionDetected ? "alert" : "on"}`;

  els.ledPill.textContent = data.alarm ? "Berkedip" : "Mati";
  els.ledPill.className = `pill ${data.alarm ? "alert" : ""}`;

  els.buzzerPill.textContent = data.alarm ? "Berbunyi" : "Diam";
  els.buzzerPill.className = `pill ${data.alarm ? "alert" : ""}`;

  els.lampPill.textContent = data.lampOn ? "Menyala" : "Mati";
  els.lampPill.className = `pill ${data.lampOn ? "on" : ""}`;

  els.lockPill.textContent = data.locked ? "Terkunci" : "Terbuka";
  els.lockPill.className = `pill ${data.locked ? "on" : "warn"}`;
  els.lockBtn.classList.toggle("active", data.locked);
  els.unlockBtn.classList.toggle("active", !data.locked);

  els.armedToggle.checked = data.armed;
  els.autoLampToggle.checked = data.autoLamp;
  els.manualLampBtn.disabled = data.autoLamp || els.conn.classList.contains("offline");
  els.manualLampBtn.textContent = data.lampOn ? "Matikan Manual" : "Nyalakan Manual";

  if (!sliderDirty) {
    els.thresholdSlider.value = data.threshold;
    els.thresholdValue.textContent = data.threshold;
  }

  els.alarmResetBtn.disabled = !data.alarm || els.conn.classList.contains("offline");

  // Mirror the physical LCD exactly
  els.lcdLine1.textContent = `T:${data.temperature.toFixed(1)}C H:${data.humidity.toFixed(0)}%`;
  els.lcdLine2.textContent = `L:${data.lightLevel} ${data.armed ? "ARM" : "OFF"}`;

  // Signature status ring
  let mode = "safe";
  let label = "AMAN";
  let sub = data.armed ? "Sistem bersenjata" : "Sistem nonaktif";
  if (!data.armed) {
    mode = "disarmed";
    label = "NONAKTIF";
  } else if (data.alarm) {
    mode = "alarm";
    label = "ALARM";
    sub = "Gerakan terdeteksi";
  }
  els.statusRing.className = `status-ring ${mode}`;
  els.ringLabel.textContent = label;
  els.ringSub.textContent = sub;
  els.ringProgress.style.strokeDashoffset = 0;

  els.lastUpdate.textContent = `Diperbarui ${new Date().toLocaleTimeString("id-ID")}`;
}

function drawSparkline(canvas, values, color) {
  const ctx = canvas.getContext("2d");
  const w = canvas.width;
  const h = canvas.height;
  ctx.clearRect(0, 0, w, h);
  if (!values || values.length < 2) return;

  const min = Math.min(...values);
  const max = Math.max(...values);
  const range = max - min || 1;
  const pad = 4;

  ctx.beginPath();
  values.forEach((v, i) => {
    const x = pad + (i / (values.length - 1)) * (w - pad * 2);
    const y = h - pad - ((v - min) / range) * (h - pad * 2);
    if (i === 0) ctx.moveTo(x, y);
    else ctx.lineTo(x, y);
  });
  ctx.strokeStyle = color;
  ctx.lineWidth = 2;
  ctx.lineJoin = "round";
  ctx.stroke();

  const last = values[values.length - 1];
  const lastX = pad + (w - pad * 2);
  const lastY = h - pad - ((last - min) / range) * (h - pad * 2);
  ctx.beginPath();
  ctx.arc(lastX, lastY, 3, 0, Math.PI * 2);
  ctx.fillStyle = color;
  ctx.fill();
}

// ---------- Polling ----------
async function pollStatus() {
  try {
    const data = await apiGet("/api/status");
    setConnected(true);
    renderStatus(data);
  } catch (err) {
    setConnected(false);
  }
}

async function pollHistory() {
  try {
    const data = await apiGet("/api/history");
    drawSparkline(els.tempChart, data.temp, "#6fa3d8");
    drawSparkline(els.lightChart, data.light, "#e2a33d");
  } catch (err) {
    // Diam saja — sparkline akan tetap menampilkan data terakhir yang berhasil diambil.
  }
}

async function sendControl(params) {
  try {
    const query = new URLSearchParams(params).toString();
    const data = await apiGet(`/api/control?${query}`);
    setConnected(true);
    renderStatus(data);
  } catch (err) {
    setConnected(false);
  }
}

// ---------- Events ----------
els.armedToggle.addEventListener("change", () => {
  sendControl({ action: "toggleArmed" });
});

els.autoLampToggle.addEventListener("change", () => {
  sendControl({ action: "toggleAutoLamp" });
});

els.manualLampBtn.addEventListener("click", () => {
  sendControl({ action: "toggleLamp" });
});

els.lockBtn.addEventListener("click", () => {
  sendControl({ action: "lockDoor" });
});

els.unlockBtn.addEventListener("click", () => {
  sendControl({ action: "unlockDoor" });
});

els.alarmResetBtn.addEventListener("click", () => {
  sendControl({ action: "resetAlarm" });
});

els.thresholdSlider.addEventListener("input", () => {
  sliderDirty = true;
  els.thresholdValue.textContent = els.thresholdSlider.value;
  clearTimeout(sliderDebounce);
  sliderDebounce = setTimeout(() => {
    sendControl({ action: "setThreshold", value: els.thresholdSlider.value }).then(() => {
      sliderDirty = false;
    });
  }, 300);
});

// ---------- Boot ----------
pollStatus();
pollHistory();
setInterval(pollStatus, 3000);
setInterval(pollHistory, 15000);
