"use strict";

const unlock = document.getElementById("unlock");
const edit = document.getElementById("edit");
const fields = document.getElementById("fields");
const code = document.getElementById("code");
const status = document.getElementById("status");
let credential = "";
let profile;
let idle;
let session = 0;

function lock() {
    session++;
    clearTimeout(idle);
    credential = "";
    profile = undefined;
    fields.replaceChildren();
    code.value = "";
    edit.hidden = true;
    unlock.hidden = false;
}

function armIdle() {
    clearTimeout(idle);
    idle = setTimeout(() => {
        lock();
        status.textContent = "Editor locked after five minutes of inactivity.";
    }, 300000);
}

async function request(candidate) {
    const headers = { Authorization: "Basic " + btoa("admin:" + credential) };
    const init = { cache: "no-store", credentials: "omit", redirect: "error", headers };
    if (candidate) {
        init.method = "PUT";
        init.body = JSON.stringify(candidate);
        headers["Content-Type"] = "application/json";
        headers["X-Advatek-Profile"] = "1";
    }
    const response = await fetch("/api/profile", init);
    if (!response.ok) throw new Error(await response.text());
    return response.json();
}

function field(parent, caption, input) {
    const label = document.createElement("label");
    label.append(caption + " ", input);
    parent.append(label);
}

function textField(parent, caption, name, value, maxLength = 24) {
    const input = document.createElement("input");
    input.name = name;
    input.value = value;
    input.required = true;
    input.maxLength = maxLength;
    field(parent, caption, input);
}

function render() {
    fields.replaceChildren();
    const home = document.createElement("select");
    home.name = "home";
    profile.pages.forEach((page, index) => {
        const option = document.createElement("option");
        option.value = String(index);
        option.textContent = page.name;
        home.append(option);
    });
    home.value = String(profile.homePage);
    field(fields, "Home page", home);
    const brightness = document.createElement("input");
    brightness.name = "brightness";
    brightness.type = "number";
    brightness.min = "25";
    brightness.max = "100";
    brightness.value = String(profile.brightness);
    brightness.required = true;
    field(fields, "Brightness (%)", brightness);
    const idleTimeout = document.createElement("select");
    idleTimeout.name = "idleMinutes";
    for (const minutes of [0, 1, 5, 15]) {
        const option = document.createElement("option");
        option.value = String(minutes);
        option.textContent = minutes ? minutes + " min" : "Never";
        idleTimeout.append(option);
    }
    idleTimeout.value = String(profile.idleMinutes);
    field(fields, "Idle timeout", idleTimeout);
    const wakeEnabled = document.createElement("input");
    wakeEnabled.type = "checkbox";
    wakeEnabled.name = "wakeEnabled";
    wakeEnabled.checked = profile.wakeEnabled;
    field(fields, "Enable touch to wake", wakeEnabled);
    textField(fields, "Wake title", "wakeTitle", profile.wakeTitle, 40);
    profile.pages.forEach((page, index) => {
        const group = document.createElement("fieldset");
        const heading = document.createElement("legend");
        heading.textContent = "Page " + (index + 1);
        group.append(heading);
        textField(group, "Page name", "name-" + index, page.name);
        page.cues.forEach((cue, tile) => textField(group, "Cue " + (tile + 1), "cue-" + index + "-" + tile, cue.label));
        fields.append(group);
    });
}

unlock.addEventListener("submit", async event => {
    event.preventDefault();
    const button = unlock.querySelector("button");
    const attempt = ++session;
    button.disabled = true;
    credential = code.value;
    code.value = "";
    try {
        const loaded = await request();
        if (attempt !== session) return;
        profile = loaded;
        render();
        unlock.hidden = true;
        edit.hidden = false;
        armIdle();
        status.textContent = "Loaded revision " + profile.revision + ".";
    } catch (error) {
        if (attempt !== session) return;
        lock();
        status.textContent = error.message;
    } finally {
        button.disabled = false;
    }
});

edit.addEventListener("input", armIdle);
edit.addEventListener("submit", async event => {
    event.preventDefault();
    const button = edit.querySelector("button");
    const attempt = session;
    button.disabled = true;
    const data = new FormData(edit);
    const candidate = {
        schemaVersion: profile.schemaVersion,
        revision: profile.revision,
        homePage: Number(data.get("home")),
        brightness: Number(data.get("brightness")),
        idleMinutes: Number(data.get("idleMinutes")),
        wakeEnabled: data.has("wakeEnabled"),
        wakeTitle: String(data.get("wakeTitle")).trim(),
        controllers: profile.controllers,
        pages: profile.pages.map((page, index) => ({
            id: page.id,
            name: String(data.get("name-" + index)).trim(),
            cues: page.cues.map((cue, tile) => ({...cue, label: String(data.get("cue-" + index + "-" + tile)).trim()})),
        })),
    };
    try {
        const saved = await request(candidate);
        if (attempt !== session) return;
        profile = saved;
        render();
        armIdle();
        status.textContent = "Saved to panel. Revision " + profile.revision + ".";
    } catch (error) {
        if (attempt === session) status.textContent = error.message;
    } finally {
        button.disabled = false;
    }
});

document.getElementById("lock").addEventListener("click", () => {
    lock();
    status.textContent = "Editor locked.";
});
window.addEventListener("pagehide", lock);
