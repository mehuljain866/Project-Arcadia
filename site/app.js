// Theme toggle with localStorage + prefers-color-scheme fallback
const root = document.documentElement;
const themeToggle = document.getElementById("themeToggle");
const themeLabel = document.getElementById("themeLabel");

function applyTheme(theme) {
  root.setAttribute("data-theme", theme);
  themeLabel.textContent = theme === "dark" ? "Light" : "Dark";
  try { localStorage.setItem("arcadia-theme", theme); } catch (e) {}
}

const savedTheme = (() => {
  try { return localStorage.getItem("arcadia-theme"); } catch (e) { return null; }
})();
const prefersDark = window.matchMedia && window.matchMedia("(prefers-color-scheme: dark)").matches;
applyTheme(savedTheme || (prefersDark ? "dark" : "light"));

themeToggle.addEventListener("click", () => {
  applyTheme(root.getAttribute("data-theme") === "dark" ? "light" : "dark");
});

// Interactive Workflow Explorer
const WORKFLOWS = {
  sd: [
    { num: "Step 1", title: "OPEN-CARD.bat", path: "Arcadia OS Essential Files\\", desc: "Unlocks the scrambled boot sector and mounts your R36S microSD card in Windows Explorer as a regular drive letter." },
    { num: "Step 2", title: "Copy ROMs", path: "D:\\nzeus\\games\\roms\\<sys>\\", desc: "Drop ROMs into the matching console folder. For PlayStation 1, copy the .cue sheet alongside its .bin file with matching case." },
    { num: "Step 3", title: "CLOSE-CARD.bat", path: "D:\\nzeus\\games\\covers\\<sys>\\", desc: "Automatically runs fetch-covers.ps1 to download missing 200x200 PNG box art from Libretro Thumbnails, then restores the boot sector." },
    { num: "Step 4", title: "Boot console", path: "/usr/local/bin/arcadia-home", desc: "Insert the card and power on. Arcadia OS rescans every console folder and loads new games and covers automatically." }
  ],
  usb: [
    { num: "Step 1", title: "Plug bottom OTG", path: "This PC\\Arcadia OS", desc: "Connect the powered-on R36S to a Windows PC using a data USB-C cable. Wait around 15 to 20 seconds for MTP to mount." },
    { num: "Step 2", title: "Drag ROMs over MTP", path: "Games\\roms\\<sys>\\", desc: "Copy games straight into the system folder inside Games. No card removal or administrator prompt is required." },
    { num: "Step 3", title: "sync-covers.bat", path: "Games\\covers\\<sys>\\", desc: "Detects Arcadia OS over MTP, fetches missing 200x200 PNG box art from Libretro, and pushes each PNG back over the cable." },
    { num: "Step 4", title: "Restart UI", path: "Settings -> Power Options", desc: "Restart the Arcadia OS UI to refresh the HOME carousel with your newly added games and artwork." }
  ]
};

let wfMode = "sd";
let wfIdx = 0;
let wfTimer = null;

const stagesEl = document.getElementById("workflowStages");
const detailEl = document.getElementById("workflowDetail");
const playBtn = document.getElementById("playWorkflow");

function renderWorkflow() {
  const list = WORKFLOWS[wfMode];
  stagesEl.innerHTML = "";
  list.forEach((st, i) => {
    const b = document.createElement("button");
    b.type = "button";
    b.className = "stage-btn" + (i === wfIdx ? " active" : "");
    b.innerHTML = `<div class="stage-num">${st.num}</div><div class="stage-title">${st.title}</div>`;
    b.addEventListener("click", () => {
      wfIdx = i;
      renderWorkflow();
    });
    stagesEl.appendChild(b);
  });
  const cur = list[wfIdx];
  detailEl.innerHTML = `<div><strong>${cur.num}: ${cur.title}</strong><p>${cur.desc}</p></div><div class="stage-path">${cur.path}</div>`;
}

document.querySelectorAll(".seg[data-mode]").forEach(btn => {
  btn.addEventListener("click", () => {
    document.querySelectorAll(".seg[data-mode]").forEach(x => {
      x.classList.remove("active");
      x.setAttribute("aria-selected", "false");
    });
    btn.classList.add("active");
    btn.setAttribute("aria-selected", "true");
    wfMode = btn.dataset.mode;
    wfIdx = 0;
    renderWorkflow();
  });
});

playBtn.addEventListener("click", () => {
  if (wfTimer) {
    clearInterval(wfTimer);
    wfTimer = null;
    playBtn.textContent = "Play cycle";
    return;
  }
  playBtn.textContent = "Pause";
  wfTimer = setInterval(() => {
    wfIdx = (wfIdx + 1) % WORKFLOWS[wfMode].length;
    renderWorkflow();
  }, 1900);
});
renderWorkflow();

// Interactive Controls & Power Simulator
let simVol = 70;
let simBri = 80;
let simFn = false;
let simAsleep = false;
let simFav = false;
let lastVolDownMs = 0;

const simScreen = document.getElementById("simScreen");
const simTab = document.getElementById("simTab");
const simVolFill = document.getElementById("simVolFill");
const simVolVal = document.getElementById("simVolVal");
const simBriFill = document.getElementById("simBriFill");
const simBriVal = document.getElementById("simBriVal");
const simState = document.getElementById("simState");
const simSliderWrap = document.getElementById("simSliderWrap");
const simSlider = document.getElementById("simSlider");
const simSliderRed = document.getElementById("simSliderRed");
const simSliderText = document.getElementById("simSliderText");
const btnFnToggle = document.getElementById("btnFnToggle");

function updateSimUI(statusMsg) {
  simVolFill.style.width = `${simVol}%`;
  simVolVal.textContent = `${simVol}%`;
  simBriFill.style.width = `${simBri}%`;
  simBriVal.textContent = `${simBri}%`;
  simTab.textContent = simFav ? "Favorites" : "All Games";
  simScreen.classList.toggle("asleep", simAsleep);
  if (statusMsg) simState.textContent = statusMsg;
}

btnFnToggle.addEventListener("click", () => {
  simFn = !simFn;
  btnFnToggle.setAttribute("aria-pressed", String(simFn));
  btnFnToggle.textContent = simFn ? "FN: Held" : "FN: Off";
  updateSimUI(simFn ? "FN held: Vol buttons now adjust brightness" : "FN released: Vol buttons adjust audio");
});

document.getElementById("btnVolUp").addEventListener("click", () => {
  if (simAsleep) return;
  if (simFn) {
    simBri = Math.min(100, simBri + 10);
    updateSimUI(`Brightness raised to ${simBri}%`);
  } else {
    simVol = Math.min(100, simVol + 10);
    updateSimUI(`Volume raised to ${simVol}%`);
  }
});

document.getElementById("btnVolDown").addEventListener("click", () => {
  if (simAsleep) return;
  if (simFn) {
    simBri = Math.max(10, simBri - 10);
    updateSimUI(`Brightness lowered to ${simBri}%`);
    return;
  }
  const now = Date.now();
  if (now - lastVolDownMs <= 380) {
    simVol = 0;
    lastVolDownMs = 0;
    updateSimUI("Double-press Vol- detected: audio muted (0%)");
  } else {
    simVol = Math.max(0, simVol - 10);
    lastVolDownMs = now;
    updateSimUI(`Volume lowered to ${simVol}%`);
  }
});

document.getElementById("btnFavJump").addEventListener("click", () => {
  if (simAsleep) return;
  simFav = !simFav;
  updateSimUI(simFav ? "L1 + R1 jumped to Favorites" : "Returned to All Games");
});

document.getElementById("btnSleep").addEventListener("click", () => {
  simSliderWrap.hidden = true;
  simSlider.value = "0";
  simSliderRed.style.width = "0%";
  simAsleep = !simAsleep;
  updateSimUI(simAsleep ? "Sleeping (s2idle, backlight off)" : `Awake (brightness restored to ${simBri}%)`);
});

document.getElementById("btnPowerHold").addEventListener("click", () => {
  simAsleep = false;
  simSliderWrap.hidden = false;
  simSlider.value = "0";
  simSliderRed.style.width = "0%";
  simSliderText.style.opacity = "1";
  updateSimUI("Power held 0.4s: slide to power off open");
});

simSlider.addEventListener("input", () => {
  const val = Number(simSlider.value);
  simSliderRed.style.width = `${val}%`;
  simSliderText.style.opacity = String(Math.max(0, 1 - val / 70));
  if (val >= 98) {
    simAsleep = true;
    simSliderWrap.hidden = true;
    updateSimUI("Powering off console (RB_POWER_OFF)");
  }
});

// Gallery Lightbox
const lightbox = document.getElementById("lightbox");
const lightboxImg = document.getElementById("lightboxImg");
const lightboxCap = document.getElementById("lightboxCap");
const lightboxClose = document.getElementById("lightboxClose");

function closeLightbox() {
  lightbox.hidden = true;
  lightboxImg.src = "";
}

document.querySelectorAll(".shot").forEach(fig => {
  fig.addEventListener("click", () => {
    lightboxImg.src = fig.dataset.src;
    lightboxImg.alt = fig.dataset.caption;
    lightboxCap.textContent = fig.dataset.caption;
    lightbox.hidden = false;
  });
});

lightboxClose.addEventListener("click", closeLightbox);
lightbox.addEventListener("click", e => {
  if (e.target === lightbox) closeLightbox();
});
document.addEventListener("keydown", e => {
  if (e.key === "Escape" && !lightbox.hidden) closeLightbox();
});

// Copy build command with safe fallback
const copyBtn = document.getElementById("copyBtn");
const buildCmd = document.getElementById("buildCmd");
copyBtn.addEventListener("click", async () => {
  const text = buildCmd.textContent;
  try {
    await navigator.clipboard.writeText(text);
    copyBtn.textContent = "Copied";
  } catch (e) {
    copyBtn.textContent = "Select & copy";
  }
  setTimeout(() => { copyBtn.textContent = "Copy"; }, 1800);
});

// Staggered scroll-reveal animations (IntersectionObserver)
const revealTargets = document.querySelectorAll(".card, .shot, .explorer, .sim-grid, .table-wrap, .sec-head");
revealTargets.forEach((el, i) => {
  el.classList.add("reveal");
  el.style.transitionDelay = `${(i % 3) * 65}ms`;
});
if ("IntersectionObserver" in window) {
  const io = new IntersectionObserver((entries) => {
    entries.forEach(entry => {
      if (entry.isIntersecting) {
        entry.target.classList.add("in");
        io.unobserve(entry.target);
      }
    });
  }, { threshold: 0.1 });
  revealTargets.forEach(el => io.observe(el));
} else {
  revealTargets.forEach(el => el.classList.add("in"));
}
