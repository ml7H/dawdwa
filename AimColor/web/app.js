const API_BASE = window.location.origin;

// Elementos de UI
const connectionDot = document.getElementById('connection-dot');
const connectionText = document.getElementById('connection-text');
const fpsVal = document.getElementById('fps-val');
const btnPause = document.getElementById('btn-pause');

// Mapeamento de Sliders
const sliders = {
    fov: document.getElementById('fov'),
    tolerance: document.getElementById('tolerance'),
    sensitivity: document.getElementById('sensitivity'),
    smoothness: document.getElementById('smoothness')
};

// Atualiza a interface com os dados do PC
async function updateState() {
    try {
        const response = await fetch(`${API_BASE}/api/state`);
        if (!response.ok) throw new Error("Erro de conexão");
        
        const data = await response.json();
        
        // Atualiza Sliders e Labels
        for (let key in sliders) {
            if (data[key] !== undefined) {
                sliders[key].value = data[key];
                const display = document.getElementById(`${key}-val`);
                if (display) display.innerText = data[key];
            }
        }

        // Status de Conexão
        connectionDot.classList.add('online');
        connectionText.innerText = "SISTEMA ONLINE";
        
        // Telemetria
        fpsVal.innerText = data.fps || "240";
        
        // Botão de Pause
        btnPause.innerText = data.paused ? "RETOMAR SISTEMA" : "PAUSAR SISTEMA";
        btnPause.style.borderColor = data.paused ? "var(--accent-magenta)" : "var(--accent-cyan)";
        btnPause.style.color = data.paused ? "var(--accent-magenta)" : "var(--accent-cyan)";

    } catch (err) {
        connectionDot.classList.remove('online');
        connectionText.innerText = "OFFLINE";
    }
}

// Envia mudança para o PC
async function sendConfig(key, value) {
    try {
        await fetch(`${API_BASE}/api/config`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body: new URLSearchParams({ [key]: value })
        });
    } catch (err) {
        console.error("Erro ao enviar config:", err);
    }
}

// Listeners de Input
Object.entries(sliders).forEach(([key, slider]) => {
    slider.addEventListener('input', (e) => {
        const val = e.target.value;
        const display = document.getElementById(`${key}-val`);
        if (display) display.innerText = val;
        sendConfig(key, val);
    });
});

// Botão de Pause
btnPause.addEventListener('click', async () => {
    try {
        const response = await fetch(`${API_BASE}/api/state`);
        const data = await response.json();
        const newState = !data.paused;
        
        await fetch(`${API_BASE}/api/config`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body: new URLSearchParams({ paused: newState })
        });
    } catch (err) {
        alert("Erro ao comunicar com o sistema.");
    }
});

// Loop de atualização (Polling)
setInterval(updateState, 200);
