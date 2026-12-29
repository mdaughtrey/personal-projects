#ifndef CONTROL_PAGE_H
#define CONTROL_PAGE_H

#include <Arduino.h>

const char control_page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>MultiSpeaker</title>
  <style>
    :root { color-scheme: light dark; font: 100%/1.5 system-ui, sans-serif; }
    * { box-sizing: border-box; }
    body { margin: 0; }
    main { max-width: 36rem; margin: auto; padding: 1rem; }
    h1 { margin: 0 0 1rem; }
    h2 { font-size: 1.125rem; margin: 1rem 0 .5rem; }
    button {
      min-width: 0; min-height: 48px; padding: .5rem; border: 1px solid GrayText;
      border-radius: .5rem; background: Canvas; color: CanvasText; font: inherit; cursor: pointer;
    }
    button:focus-visible { outline: 2px solid Highlight; outline-offset: 2px; }
    #sources, .controls { display: grid; gap: .5rem; }
    #sources button { padding: .625rem .75rem; text-align: left; overflow-wrap: anywhere; }
    #sources strong, #sources span { display: block; }
    #sources [aria-pressed="true"] { background: navy; color: white; border-color: navy; }
    .controls { grid-template-columns: repeat(6, minmax(0, 1fr)); }
    .controls button { grid-column: span 2; display: grid; place-items: center; }
    .controls .volume { grid-column: span 3; }
    .controls svg { width: 24px; height: 24px; fill: currentColor; }
    .pause-icon, .play[data-playing="true"] .play-icon { display: none; }
    .play[data-playing="true"] .pause-icon { display: inline; }
    p { margin: .5rem 0; }
    p:empty { display: none; }
  </style>
</head>
<body>
  <main>
    <h1>MultiSpeaker</h1>
    <h2>Sources</h2>
    <div id="sources"></div>
    <p id="status" role="status">Loading source status...</p>
    <h2 id="media-title">Media controls</h2>
    <div class="controls" role="group" aria-labelledby="media-title">
      <button type="button" data-path="/prevtrack" aria-label="Previous track" title="Previous track">
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 6h2v12H6zm3 6 9-6v12z"/></svg>
      </button>
      <button type="button" class="play" data-path="/playpause" aria-label="Play / Pause" title="Play / Pause">
        <svg viewBox="0 0 24 24" aria-hidden="true">
          <path class="play-icon" d="M8 5v14l11-7z"/>
          <path class="pause-icon" d="M6 5h4v14H6zm8 0h4v14h-4z"/>
        </svg>
      </button>
      <button type="button" data-path="/nextrack" aria-label="Next track" title="Next track">
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 6v12l9-6zm10 0h2v12h-2z"/></svg>
      </button>
      <button type="button" class="volume" data-path="/voldown" aria-label="Volume down" title="Volume down">
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 9h4l5-4v14l-5-4H3zm12 2h7v2h-7z"/></svg>
      </button>
      <button type="button" class="volume" data-path="/volup" aria-label="Volume up" title="Volume up">
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 9h4l5-4v14l-5-4H3zm12 2h2.5V8.5h2V11H22v2h-2.5v2.5h-2V13H15z"/></svg>
      </button>
    </div>
    <p id="command-status" role="status"></p>
    <noscript>Enable JavaScript to view source status and control playback.</noscript>
  </main>
  <template id="source-card">
    <button type="button" aria-pressed="false">
      <strong></strong>
      <span>Bluetooth: <output class="connection">Unknown</output></span>
      <span>Audio: <output class="audio">Unknown</output></span>
    </button>
  </template>
  <script>
    const sources = document.getElementById('sources');
    const statusMessage = document.getElementById('status');
    const commandStatus = document.getElementById('command-status');
    const sourceCard = document.getElementById('source-card');
    const mediaButtons = document.querySelectorAll('[data-path]');
    const playButton = document.querySelector('.play');
    const sourceNames = ['Source 1 (Leader)', 'Source 2', 'Source 3', 'Source 4'];
    const sourceFields = [];
    let statusRequest;
    let commandPending = false;

    async function request(path) {
      const abort = new AbortController();
      const timeout = setTimeout(() => abort.abort(), 4000);
      try {
        const response = await fetch(path, {cache: 'no-store', signal: abort.signal});
        if (!response.ok) throw new Error('Request failed');
        if (path !== '/sources') return;
        const devices = await response.json();
        if (!Array.isArray(devices) || devices.length !== sourceFields.length ||
            devices.some(device => typeof device?.connection_state !== 'string' ||
                                   typeof device?.audio_state !== 'string')) {
          throw new Error('Invalid source status');
        }
        return devices;
      } finally {
        clearTimeout(timeout);
      }
    }

    function renderStatus(devices) {
      let playbackState;
      for (const [index, fields] of sourceFields.entries()) {
        const device = devices?.[index];
        const selected = device?.selected === 'true' || device?.selected === true;
        if (selected && device.connection_state === 'Connected') playbackState = device.audio_state;
        fields.button.setAttribute('aria-pressed', String(selected));
        fields.title.textContent = sourceNames[index] + (selected ? ' - Selected' : '');
        const connection = device?.connection_state ?? 'Unknown';
        const peer = connection === 'Connected' && device.name && device.name !== 'Not Connected'
          ? ' (' + device.name + ')' : '';
        fields.connection.textContent = connection + peer;
        fields.audio.textContent = device?.audio_state === 'Started' ? 'Streaming' :
          device?.audio_state === 'Suspend' ? 'Suspended' : device?.audio_state ?? 'Unknown';
      }
      const playing = playbackState === 'Started';
      const label = playing ? 'Pause' : playbackState === 'Suspend' ? 'Play' : 'Play / Pause';
      playButton.dataset.playing = String(playing);
      playButton.setAttribute('aria-label', label);
      playButton.title = label;
    }

    async function loadStatus() {
      try {
        renderStatus(await request('/sources'));
        statusMessage.textContent = '';
      } catch {
        renderStatus(null);
        statusMessage.textContent = 'Could not load source status. Retrying...';
      }
    }

    async function sendCommand(path, sourceId) {
      if (commandPending) return;
      commandPending = true;
      const buttons = [...sourceFields.map(fields => fields.button), ...mediaButtons];
      for (const button of buttons) button.setAttribute('aria-disabled', 'true');
      const selecting = sourceId !== undefined;
      commandStatus.textContent = selecting ? 'Selecting ' + sourceNames[sourceId] + '...' : '';
      try {
        await statusRequest;
        await request(path);
        commandStatus.textContent = '';
      } catch {
        commandStatus.textContent = selecting ? 'Could not confirm the selection. Try again.' :
          'The leader did not confirm the media command.';
      } finally {
        if (selecting || path === '/playpause') await loadStatus();
        for (const button of buttons) button.removeAttribute('aria-disabled');
        commandPending = false;
      }
    }

    for (const [sourceId, name] of sourceNames.entries()) {
      const button = sourceCard.content.firstElementChild.cloneNode(true);
      button.dataset.sourceId = sourceId;
      const title = button.querySelector('strong');
      title.textContent = name;
      sourceFields.push({
        button,
        title,
        connection: button.querySelector('.connection'),
        audio: button.querySelector('.audio')
      });
      button.addEventListener('click', () => sendCommand('/select?source_id=' + sourceId, sourceId));
      sources.append(button);
    }
    for (const button of mediaButtons) {
      button.addEventListener('click', () => sendCommand(button.dataset.path));
    }
    async function refreshStatus() {
      if (!document.hidden && !commandPending) {
        statusRequest = loadStatus();
        await statusRequest;
        statusRequest = null;
      }
      setTimeout(refreshStatus, 2000);
    }
    refreshStatus();
  </script>
</body>
</html>
)HTML";

#endif
