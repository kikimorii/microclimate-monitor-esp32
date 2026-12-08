#pragma once

#include <Arduino.h>

static const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport"
          content="width=device-width, initial-scale=1.0">

    <title>Microclimate Monitor</title>

    <style>
        * {
            box-sizing: border-box;
        }

        body {
            margin: 0;
            padding: 24px 16px;
            background: #f1f5f9;
            color: #0f172a;
            font-family: Arial, sans-serif;
            font-size: 14px;
        }

        .container {
            max-width: 440px;
            margin: 0 auto;
            padding: 24px;
            background: #ffffff;
            border: 1px solid #e2e8f0;
            border-radius: 16px;
            box-shadow: 0 4px 16px rgba(0, 0, 0, 0.05);
        }

        .header {
            display: flex;
            align-items: center;
            gap: 12px;
            padding-bottom: 20px;
            border-bottom: 1px solid #e2e8f0;
        }

        .logo {
            display: flex;
            align-items: center;
            justify-content: center;
            width: 44px;
            height: 44px;
            flex-shrink: 0;
            background: #2563eb;
            color: #ffffff;
            border-radius: 12px;
        }

        h1 {
            margin: 0 0 5px;
            font-size: 20px;
        }

        .subtitle {
            margin: 0;
            color: #64748b;
            font-size: 13px;
        }

        .status-card {
            margin: 20px 0;
            padding: 14px;
            background: #f8fafc;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
        }

        .status-label {
            margin-bottom: 8px;
            color: #64748b;
            font-size: 12px;
        }

        .status-row {
            display: flex;
            align-items: center;
            gap: 8px;
            font-weight: bold;
        }

        .status-dot {
            width: 9px;
            height: 9px;
            border-radius: 50%;
            background: #94a3b8;
        }

        .status-dot.connected {
            background: #16a34a;
        }

        .status-dot.connecting {
            background: #2563eb;
            animation: pulse 1.2s infinite;
        }

        .status-dot.setup {
            background: #eab308;
        }

        .status-dot.error {
            background: #dc2626;
        }

        @keyframes pulse {
            50% {
                opacity: 0.3;
            }
        }

        .status-details {
            margin-top: 8px;
            color: #64748b;
            font-size: 12px;
            line-height: 1.6;
            white-space: pre-line;
            overflow-wrap: anywhere;
        }

        .section-header {
            display: flex;
            align-items: center;
            justify-content: space-between;
            gap: 8px;
            margin-bottom: 12px;
        }

        h2 {
            margin: 0;
            font-size: 15px;
        }

        button {
            font-family: inherit;
            font-size: 14px;
            cursor: pointer;
            transition: background 0.15s;
        }

        button:disabled {
            opacity: 0.5;
            cursor: not-allowed;
        }

        .refresh-button {
            display: flex;
            align-items: center;
            gap: 6px;
            padding: 8px 10px;
            color: #334155;
            background: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            font-size: 12px;
        }

        .refresh-button:hover:not(:disabled) {
            background: #f1f5f9;
        }

        .network-list {
            max-height: 260px;
            overflow-y: auto;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
        }

        .network-item {
            display: flex;
            align-items: center;
            gap: 12px;
            width: 100%;
            padding: 13px 12px;
            text-align: left;
            background: #ffffff;
            border: none;
            border-bottom: 1px solid #e2e8f0;
        }

        .network-item:last-child {
            border-bottom: none;
        }

        .network-item:hover:not(:disabled) {
            background: #f8fafc;
        }

        .network-item.selected {
            background: #eff6ff;
        }

        .network-icon {
            flex-shrink: 0;
            color: #64748b;
        }

        .network-item.selected .network-icon {
            color: #2563eb;
        }

        .network-info {
            flex: 1;
            min-width: 0;
        }

        .network-name {
            color: #0f172a;
            font-weight: bold;
            overflow-wrap: anywhere;
        }

        .network-details {
            margin-top: 4px;
            color: #64748b;
            font-size: 11px;
        }

        .network-security {
            flex-shrink: 0;
            color: #64748b;
        }

        .empty-message {
            padding: 24px 12px;
            color: #64748b;
            text-align: center;
            font-size: 13px;
        }

        form {
            margin-top: 22px;
        }

        .form-group {
            margin-bottom: 16px;
        }

        label {
            display: block;
            margin-bottom: 7px;
            font-size: 13px;
            font-weight: bold;
        }

        input {
            width: 100%;
            padding: 12px;
            color: #0f172a;
            background: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            font-family: inherit;
            font-size: 16px;
            outline: none;
        }

        input:focus {
            border-color: #2563eb;
            box-shadow: 0 0 0 3px #dbeafe;
        }

        input:disabled {
            background: #f1f5f9;
        }

        .password-wrapper {
            position: relative;
        }

        .password-wrapper input {
            padding-right: 46px;
        }

        .password-toggle {
            position: absolute;
            top: 0;
            right: 0;
            display: flex;
            align-items: center;
            justify-content: center;
            width: 44px;
            height: 100%;
            background: transparent;
            color: #64748b;
            border: none;
        }

        .connect-button {
            width: 100%;
            padding: 13px;
            color: #ffffff;
            background: #2563eb;
            border: none;
            border-radius: 8px;
            font-weight: bold;
        }

        .connect-button:hover:not(:disabled) {
            background: #1d4ed8;
        }

        .message {
            display: none;
            margin-top: 14px;
            padding: 12px;
            border-radius: 8px;
            font-size: 13px;
            line-height: 1.5;
            overflow-wrap: anywhere;
        }

        .message.info {
            display: block;
            background: #eff6ff;
            color: #1d4ed8;
        }

        .message.success {
            display: block;
            background: #f0fdf4;
            color: #166534;
        }

        .message.error {
            display: block;
            background: #fef2f2;
            color: #b91c1c;
        }

        .hint {
            margin-top: 12px;
            color: #64748b;
            font-size: 11px;
            line-height: 1.5;
            text-align: center;
        }

        .footer {
            margin-top: 24px;
            padding-top: 16px;
            border-top: 1px solid #e2e8f0;
            color: #94a3b8;
            text-align: center;
            font-size: 11px;
        }

        @media (max-width: 380px) {
            body {
                padding: 12px;
            }

            .container {
                padding: 18px;
            }

            h1 {
                font-size: 18px;
            }
        }
    </style>
</head>

<body>
    <main class="container">

        <header class="header">
            <div class="logo">
                <svg width="26" height="26"
                     viewBox="0 0 24 24"
                     fill="none"
                     stroke="currentColor"
                     stroke-width="1.8"
                     stroke-linecap="round"
                     stroke-linejoin="round">
                    <path d="M9 14.5V5a3 3 0 0 1 6 0v9.5
                             a5 5 0 1 1-6 0Z"/>
                    <path d="M12 9v8"/>
                    <circle cx="12" cy="18" r="1.5"
                            fill="currentColor"/>
                </svg>
            </div>

            <div>
                <h1>Microclimate Monitor</h1>
                <p class="subtitle">Wi-Fi Configuration</p>
            </div>
        </header>

        <section class="status-card">
            <div class="status-label">
                Connection status
            </div>

            <div class="status-row" aria-live="polite">
                <span id="statusDot"
                      class="status-dot"></span>

                <span id="statusText">
                    Loading...
                </span>
            </div>

            <div id="statusDetails"
                 class="status-details">
            </div>
        </section>

        <section>
            <div class="section-header">
                <h2>Available networks</h2>

                <button id="refreshButton"
                        class="refresh-button"
                        type="button">

                    <svg width="14" height="14"
                         viewBox="0 0 24 24"
                         fill="none"
                         stroke="currentColor"
                         stroke-width="2"
                         stroke-linecap="round"
                         stroke-linejoin="round">
                        <path d="M20 7v5h-5"/>
                        <path d="M4 17v-5h5"/>
                        <path d="M6 8a7 7 0 0 1 12-2l2 6"/>
                        <path d="M18 16a7 7 0 0 1-12 2l-2-6"/>
                    </svg>

                    <span id="refreshText">Refresh</span>
                </button>
            </div>

            <div id="networkList"
                 class="network-list"
                 aria-live="polite">

                <div class="empty-message">
                    Searching for networks...
                </div>
            </div>
        </section>

        <form id="connectForm">

            <div class="form-group">
                <label for="ssid">
                    Network name (SSID)
                </label>

                <input id="ssid"
                       name="ssid"
                       type="text"
                       maxlength="32"
                       placeholder="Select or enter a network"
                       autocomplete="off"
                       required>
            </div>

            <div class="form-group">
                <label for="password">
                    Password
                </label>

                <div class="password-wrapper">
                    <input id="password"
                           name="password"
                           type="password"
                           maxlength="64"
                           placeholder="Enter Wi-Fi password"
                           autocomplete="off">

                    <button id="passwordToggle"
                            class="password-toggle"
                            type="button"
                            aria-label="Show password"
                            aria-pressed="false">

                        <svg width="20" height="20"
                             viewBox="0 0 24 24"
                             fill="none"
                             stroke="currentColor"
                             stroke-width="1.8"
                             stroke-linecap="round"
                             stroke-linejoin="round">
                            <path d="M2 12s4-7 10-7
                                     10 7 10 7-4 7-10 7
                                     -10-7-10-7Z"/>
                            <circle cx="12" cy="12" r="3"/>
                            <path id="eyeSlash"
                                  d="M3 3l18 18"
                                  style="display:none"/>
                        </svg>
                    </button>
                </div>
            </div>

            <button id="connectButton"
                    class="connect-button"
                    type="submit">
                Connect to Wi-Fi
            </button>

            <div id="message"
                 class="message"
                 role="status">
            </div>

            <div class="hint">
                Only 2.4 GHz Wi-Fi networks are supported.
            </div>
        </form>

        <footer class="footer">
            Microclimate Monitor &middot; ESP32
        </footer>

    </main>

    <script>
        const $ = id => document.getElementById(id);

        const networkList = $('networkList');
        const refreshButton = $('refreshButton');
        const connectButton = $('connectButton');
        const ssidInput = $('ssid');
        const passwordInput = $('password');

        let scanning = false;
        let connecting = false;
        let submitting = false;
        let connectionRequested = false;
        let statusLoading = false;

        let selectedSSID = '';
        let networks = [];

        const sleep = ms =>
            new Promise(resolve => setTimeout(resolve, ms));

        // ==========================================
        // API
        // ==========================================

        async function api(url, options = {}) {
            const controller = new AbortController();

            const timeout = setTimeout(
                () => controller.abort(),
                8000
            );

            try {
                const response = await fetch(url, {
                    ...options,
                    cache: 'no-store',
                    signal: controller.signal
                });

                const data = await response.json();

                if (!response.ok || !data.success) {
                    throw new Error(
                        data.message || 'Request failed'
                    );
                }

                return data;
            } finally {
                clearTimeout(timeout);
            }
        }

        // ==========================================
        // UI UTILITIES
        // ==========================================

        function showMessage(text, type = 'info') {
            const message = $('message');

            message.textContent = text;
            message.className = 'message ' + type;
        }

        function clearMessage() {
            $('message').textContent = '';
            $('message').className = 'message';
        }

        function showNetworkMessage(text) {
            networkList.replaceChildren();

            const element = document.createElement('div');

            element.className = 'empty-message';
            element.textContent = text;

            networkList.appendChild(element);
        }

        function updateControls() {
            const busy = connecting || submitting;

            refreshButton.disabled = scanning || busy;
            connectButton.disabled = scanning || busy;

            ssidInput.disabled = busy;
            passwordInput.disabled = busy;

            $('refreshText').textContent = scanning
                ? 'Scanning...'
                : 'Refresh';

            connectButton.textContent = busy
                ? 'Connecting...'
                : 'Connect to Wi-Fi';

            networkList
                .querySelectorAll('.network-item')
                .forEach(item => {
                    item.disabled = busy || scanning;
                });
        }

        // ==========================================
        // SIGNAL STRENGTH
        // ==========================================

        function signalLevel(rssi) {
            if (rssi >= -55) return 4;
            if (rssi >= -67) return 3;
            if (rssi >= -75) return 2;

            return 1;
        }

        function createSignalIcon(rssi) {
            const level = signalLevel(rssi);

            const svg = document.createElementNS(
                'http://www.w3.org/2000/svg',
                'svg'
            );

            svg.setAttribute('width', '22');
            svg.setAttribute('height', '22');
            svg.setAttribute('viewBox', '0 0 24 24');
            svg.setAttribute('class', 'network-icon');

            for (let i = 0; i < 4; i++) {
                const bar = document.createElementNS(
                    'http://www.w3.org/2000/svg',
                    'rect'
                );

                const height = 5 + i * 4;

                bar.setAttribute('x', 2 + i * 6);
                bar.setAttribute('y', 22 - height);
                bar.setAttribute('width', 4);
                bar.setAttribute('height', height);
                bar.setAttribute('rx', 1);
                bar.setAttribute('fill', 'currentColor');

                bar.setAttribute(
                    'opacity',
                    i < level ? '1' : '0.2'
                );

                svg.appendChild(bar);
            }

            return svg;
        }

        // ==========================================
        // NETWORK LIST
        // ==========================================

        function renderNetworks() {
            networkList.replaceChildren();

            if (!networks.length) {
                showNetworkMessage('No networks found');
                return;
            }

            networks.forEach(network => {
                const item = document.createElement('button');

                item.type = 'button';
                item.className = 'network-item';

                if (network.ssid === selectedSSID) {
                    item.classList.add('selected');
                }

                const info = document.createElement('div');
                info.className = 'network-info';

                const name = document.createElement('div');
                name.className = 'network-name';
                name.textContent = network.ssid;

                const details = document.createElement('div');
                details.className = 'network-details';

                details.textContent =
                    network.rssi + ' dBm' +
                    ' | Channel ' + network.channel;

                const security = document.createElement('span');

                security.className = 'network-security';

                security.innerHTML = network.secure
                    ? '<svg width="16" height="16" ' +
                      'viewBox="0 0 24 24" fill="none" ' +
                      'stroke="currentColor" stroke-width="2">' +
                      '<rect x="5" y="10" width="14" ' +
                      'height="11" rx="2"/>' +
                      '<path d="M8 10V7a4 4 0 0 1 8 0v3"/>' +
                      '</svg>'
                    : 'Open';

                info.append(name, details);

                item.append(
                    createSignalIcon(network.rssi),
                    info,
                    security
                );

                item.addEventListener('click', () => {
                    if (selectedSSID !== network.ssid) {
                        passwordInput.value = '';
                    }

                    selectedSSID = network.ssid;
                    ssidInput.value = network.ssid;

                    renderNetworks();

                    if (network.secure) {
                        passwordInput.focus();
                    }
                });

                networkList.appendChild(item);
            });

            updateControls();
        }

        // ==========================================
        // ASYNCHRONOUS NETWORK SCAN
        // ==========================================

        async function scanNetworks() {
            if (scanning || connecting || submitting) {
                return;
            }

            scanning = true;

            updateControls();
            showNetworkMessage('Searching for networks...');

            try {
                await api('/api/scan', {
                    method: 'POST'
                });

                let result = null;

                for (let attempt = 0; attempt < 30; attempt++) {
                    await sleep(1000);

                    const data = await api('/api/scan/results');

                    if (!data.scanning) {
                        result = data.networks;
                        break;
                    }
                }

                if (!result) {
                    throw new Error('Network scan timed out');
                }

                // Keep the strongest access point
                // for each network name.

                const unique = new Map();

                result.forEach(network => {
                    const previous = unique.get(network.ssid);

                    if (!previous ||
                        network.rssi > previous.rssi) {

                        unique.set(network.ssid, network);
                    }
                });

                networks = Array.from(unique.values());

                networks.sort((a, b) => b.rssi - a.rssi);

                renderNetworks();

            } catch (error) {
                showNetworkMessage(
                    'Scan failed. Tap Refresh to try again.'
                );

            } finally {
                scanning = false;
                updateControls();
            }
        }

        // ==========================================
        // CONNECTION STATUS
        // ==========================================

        async function updateStatus() {
            if (statusLoading || submitting) {
                return;
            }

            statusLoading = true;

            try {
                const data = await api('/api/status');

                const dot = $('statusDot');
                const text = $('statusText');
                const details = $('statusDetails');

                dot.className = 'status-dot';

                connecting = data.status === 'CONNECTING';

                if (connecting) {
                    dot.classList.add('connecting');
                    text.textContent = 'Connecting...';

                    details.textContent =
                        'Network: ' + data.ssid;

                } else if (data.connected) {
                    dot.classList.add('connected');
                    text.textContent = 'Connected';

                    details.textContent =
                        'Network: ' + data.ssid + '\n' +
                        'IP address: ' + data.ip + '\n' +
                        'Signal: ' + data.rssi + ' dBm';

                    if (connectionRequested) {
                        showMessage(
                            'Wi-Fi connection established successfully.',
                            'success'
                        );

                        passwordInput.value = '';
                        connectionRequested = false;
                    }

                } else if (data.status === 'ERROR') {
                    dot.classList.add('error');
                    text.textContent = 'Connection failed';

                    details.textContent =
                        'Check network availability and credentials.';

                    if (connectionRequested) {
                        showMessage(
                            'Unable to connect. Check the password ' +
                            'and try again.',
                            'error'
                        );

                        connectionRequested = false;
                    }

                } else if (data.accessPoint) {
                    dot.classList.add('setup');
                    text.textContent = 'Setup mode';

                    details.textContent =
                        'Access point: ' + data.apIp;

                } else {
                    text.textContent = 'Disconnected';
                    details.textContent = '';
                }

                updateControls();

            } catch (error) {
                $('statusDot').className = 'status-dot';

                $('statusText').textContent =
                    'Device unavailable';

                $('statusDetails').textContent =
                    'Make sure you are connected to Microclimate-Setup.';

            } finally {
                statusLoading = false;
            }
        }

        // ==========================================
        // CONNECT FORM
        // ==========================================

        $('connectForm').addEventListener(
            'submit',
            async event => {
                event.preventDefault();

                if (scanning || connecting || submitting) {
                    return;
                }

                clearMessage();

                const ssid = ssidInput.value;
                const password = passwordInput.value;

                const encoder = new TextEncoder();

                if (!ssid.length ||
                    encoder.encode(ssid).length > 32 ||
                    encoder.encode(password).length > 64) {

                    showMessage(
                        'Invalid network credentials.',
                        'error'
                    );

                    return;
                }

                const body = new URLSearchParams({
                    ssid: ssid,
                    password: password
                });

                submitting = true;
                connectionRequested = true;

                updateControls();

                showMessage(
                    'Connecting to ' + ssid + '...',
                    'info'
                );

                try {
                    await api('/api/connect', {
                        method: 'POST',
                        body: body
                    });

                    connecting = true;

                } catch (error) {
                    showMessage(
                        'Connection request could not be confirmed. ' +
                        'Checking device status...',
                        'info'
                    );

                } finally {
                    submitting = false;

                    updateControls();
                    await updateStatus();
                }
            }
        );

        // ==========================================
        // PASSWORD VISIBILITY
        // ==========================================

        $('passwordToggle').addEventListener(
            'click',
            () => {
                const visible =
                    passwordInput.type === 'password';

                passwordInput.type =
                    visible ? 'text' : 'password';

                $('eyeSlash').style.display =
                    visible ? 'block' : 'none';

                $('passwordToggle').setAttribute(
                    'aria-label',
                    visible ? 'Hide password' : 'Show password'
                );

                $('passwordToggle').setAttribute(
                    'aria-pressed',
                    String(visible)
                );
            }
        );

        // ==========================================
        // EVENT LISTENERS
        // ==========================================

        refreshButton.addEventListener(
            'click',
            scanNetworks
        );

        ssidInput.addEventListener('input', () => {
            selectedSSID = ssidInput.value;
            renderNetworks();
        });

        // ==========================================
        // INITIALIZATION
        // ==========================================

        async function initialize() {
            await updateStatus();

            if (!connecting) {
                scanNetworks();
            }

            setInterval(updateStatus, 2000);
        }

        initialize();
    </script>
</body>
</html>
)rawliteral";
