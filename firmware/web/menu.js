document.documentElement.lang = "de";
document.title = "Haltestellenanzeige";
const viewport = document.createElement("meta");
viewport.name = "viewport";
viewport.content = "width=device-width, initial-scale=1";
document.head.append(viewport);

const app = document.querySelector("esp-app");
app.innerHTML = `
<header>
  <h1>HALTESTELLENANZEIGE</h1>
  <div class="current"><span class="stop">H</span><strong id="active">Keine Haltestelle</strong></div>
</header>
<p id="notice" role="status">Verbindung wird hergestellt …</p>
<fieldset disabled>
  <details open>
    <summary>Suche</summary>
    <form id="search">
      <input id="query" type="search" aria-label="Ort und Haltestelle oder ID" placeholder="Ort, Haltestelle oder ID" required maxlength="100">
      <button>Suchen</button>
    </form>
    <p id="status" role="status"></p>
    <form id="save" hidden>
      <select id="stops" aria-label="Haltestelle" required></select>
      <button disabled>Speichern</button>
    </form>
  </details>
  <details>
    <summary>Fahrplan</summary>
    <label>Nur Linien<input id="include" placeholder="z. B. 11, 12"></label>
    <label>Ohne Linien<input id="exclude" placeholder="z. B. 15, 16"></label>
    <label>Fußweg (min)<input id="walk" type="number" inputmode="numeric" min="0" max="60"></label>
  </details>
  <details>
    <summary>Anzeige</summary>
    <label>Helligkeit<output id="percent"></output><input id="brightness" type="range" min="0" max="100"></label>
    <label>Farbe<select id="color"></select></label>
    <label>Präfix ausblenden<input id="prefix" maxlength="80" placeholder="z. B. Essen"></label>
  </details>
  <details>
    <summary>Nachtruhe</summary>
    <label>Display an<input id="enabled" type="checkbox" role="switch"></label>
    <label>Von<select id="start"></select></label>
    <label>Bis<select id="end"></select></label>
    <p>Gleiche Zeiten deaktivieren die Nachtruhe.</p>
  </details>
  <details>
    <summary>Wartung</summary>
    <div class="row">WLAN<output id="wifi"></output></div>
    <div class="row">Firmware<output id="version"></output></div>
    <div class="row">Update<output id="update"></output></div>
  </details>
</fieldset>`;

const $ = id => document.getElementById(id);
for (const hour of [$("start"), $("end")]) {
  for (let h = 0; h < 24; h++) hour.add(new Option(String(h).padStart(2, "0") + ":00", h));
}

// The ESPHome API uses the original entity names, also used for flash storage.
const fields = {
  "text/Nur diese Linien (kommagetrennt)": "include",
  "text/Diese Linien ausblenden (kommagetrennt)": "exclude",
  "number/Fußweg in Minuten": "walk",
  "number/Displayhelligkeit": "brightness",
  "select/Kontrastfarbe": "color",
  "text/Haltestellen-Präfix ausblenden": "prefix",
  "switch/Display aktiv": "enabled",
  "number/Nachtruhe Beginn": "start",
  "number/Nachtruhe Ende": "end",
};
const statusId = "text_sensor/Haltestellensuche";
const queryId = "text/Haltestelle suchen (Ort und Name oder ID)";
const choiceId = "select/Haltestelle";

// ESPHome validates UTF-8 bytes, while HTML maxlength counts UTF-16 code units.
function withinLimit(input) {
  const valid = input.maxLength < 0 || new TextEncoder().encode(input.value).length <= input.maxLength;
  input.setCustomValidity(valid ? "" : "Eingabe zu lang. Bitte kürzen.");
  if (!valid) input.reportValidity();
  return valid;
}
app.addEventListener("input", event => event.target.setCustomValidity(""));

async function post(id, value) {
  const [domain, name] = id.split("/");
  const action = domain === "switch" ? (value ? "turn_on" : "turn_off") : "set";
  const body = domain === "switch" ? null : new URLSearchParams({[domain === "select" ? "option" : "value"]: value});
  const response = await fetch("/" + domain + "/" + encodeURIComponent(name) + "/" + action, {method: "POST", body});
  if (!response.ok) throw new Error("Speichern fehlgeschlagen");
}

function updatePercent() {
  $("percent").textContent = $("brightness").value + " %";
}
$("brightness").oninput = updatePercent;
const last = new Map();
function showValue(input, value) {
  if (input.type === "checkbox") input.checked = value;
  else input.value = value;
  if (input.id === "brightness") updatePercent();
}
for (const [id, key] of Object.entries(fields)) {
  const input = $(key);
  input.disabled = true;
  input.onchange = async () => {
    if (input.type === "text" && !withinLimit(input)) return;
    if (!input.checkValidity() || (input.type === "number" && !input.value)) {
      input.reportValidity();
      showValue(input, last.get(id));
      return;
    }
    try {
      await post(id, input.type === "checkbox" ? input.checked : input.value);
      $("notice").textContent = "";
    } catch {
      showValue(input, last.get(id));
      $("notice").textContent = "Nicht gespeichert. Verbindung prüfen.";
    }
  };
}

let revision = 0;
let editing = false;
function resetChoices() {
  revision++;
  $("save").hidden = true;
  $("stops").replaceChildren();
  $("save").querySelector("button").disabled = true;
}
$("query").oninput = () => {
  editing = true;
  resetChoices();
  $("status").textContent = "";
};
$("search").onsubmit = async event => {
  event.preventDefault();
  const term = $("query").value.trim();
  if (!term || !withinLimit($("query"))) return;
  editing = false;
  resetChoices();
  $("status").textContent = "Suche läuft …";
  try {
    await post(queryId, term);
  } catch {
    $("status").textContent = "Suche fehlgeschlagen";
  }
};
$("stops").onchange = () => {
  $("save").querySelector("button").disabled = !$("stops").value;
};
$("save").onsubmit = async event => {
  event.preventDefault();
  const id = $("stops").value;
  if (!id) return;
  $("save").querySelector("button").disabled = true;
  try {
    await post(choiceId, id);
  } catch {
    $("status").textContent = "Nicht gespeichert";
    $("stops").onchange();
  }
};

async function showSearch(status) {
  if (editing) return;
  resetChoices();
  const request = revision;
  $("status").textContent = status;
  if (status !== "Bitte auswählen") return;
  try {
    const response = await fetch("/" + choiceId + "?detail=all", {cache: "no-store"});
    if (!response.ok) throw new Error();
    const {option: [, ...stops]} = await response.json();
    if (request !== revision) return;
    if (!stops.length) throw new Error();
    const names = stops.map(option => option.slice(0, option.lastIndexOf(" · ")));
    $("stops").add(new Option("Haltestelle wählen", ""));
    for (const [index, option] of stops.entries()) {
      const name = names[index];
      const label = names.indexOf(name) === names.lastIndexOf(name)
        ? name
        : name + " · " + decodeURIComponent(option.slice(option.lastIndexOf(" · ") + 3).replaceAll("+", " "));
      $("stops").add(new Option(label, option));
    }
    $("status").textContent = stops.length + " Treffer";
    $("save").hidden = false;
  } catch {
    if (request === revision) $("status").textContent = "Bitte erneut suchen";
  }
}

const events = new EventSource("/events");
events.onopen = () => {
  app.querySelector("fieldset").disabled = false;
  $("notice").textContent = "";
};
events.onerror = () => {
  app.querySelector("fieldset").disabled = true;
  $("notice").textContent = "Verbindung getrennt. Nach 10 Minuten die Anzeige neu starten.";
};
events.addEventListener("state", event => {
  const data = JSON.parse(event.data);
  const {id, state, value} = data;
  if (id === statusId) return showSearch(value);
  if (id === "text_sensor/Aktive Haltestelle") $("active").textContent = value || "Keine Haltestelle";
  if (id === "sensor/WLAN-Signalstärke") $("wifi").textContent = state;
  if (id === "update/Firmware") {
    if (data.current_version) $("version").textContent = data.current_version;
    $("update").textContent = ({"NO UPDATE": "Aktuell", "UPDATE AVAILABLE": "Verfügbar",
      "INSTALLING": "Wird installiert"})[state] || "Ausstehend";
  }
  if (!Object.prototype.hasOwnProperty.call(fields, id)) return;
  const input = $(fields[id]);
  if (data.option) input.replaceChildren(...data.option.map(name => new Option(name, name)));
  if (data.max_length) input.maxLength = data.max_length;
  input.disabled = false;
  last.set(id, value);
  if (input !== document.activeElement || input.type !== "text") showValue(input, value);
});
