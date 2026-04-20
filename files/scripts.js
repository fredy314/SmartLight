let isUpdating = false;

// Генерація кнопок-пресетів (27 комбінацій)
function generatePresets() {
    const container = document.getElementById('presets-container');
    const values = [0, 127, 255];
    
    values.forEach(r => {
        values.forEach(g => {
            values.forEach(b => {
                const btn = document.createElement('div');
                btn.className = 'preset-btn';
                btn.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
                
                // Додаємо білу або сіру рамку для кращої видимості чорного кольору
                if (r === 0 && g === 0 && b === 0) {
                    btn.style.borderColor = '#666';
                }
                
                btn.onclick = () => {
                    document.getElementById('slider-r').value = r;
                    document.getElementById('slider-g').value = g;
                    document.getElementById('slider-b').value = b;
                    updateColorPreview();
                    sendColor();
                };
                container.appendChild(btn);
            });
        });
    });
}

function updateColorPreview() {
    const r = document.getElementById('slider-r').value;
    const g = document.getElementById('slider-g').value;
    const b = document.getElementById('slider-b').value;
    
    document.getElementById('val-r').innerText = r;
    document.getElementById('val-g').innerText = g;
    document.getElementById('val-b').innerText = b;
    
    const preview = document.getElementById('color-preview');
    preview.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
    
    if (document.getElementById('power-btn').classList.contains('btn-on')) {
        const br = document.getElementById('slider-br').value / 100;
        preview.style.boxShadow = `0 0 20px rgba(${Math.round(r * br)}, ${Math.round(g * br)}, ${Math.round(b * br)}, 0.8)`;
    } else {
        preview.style.boxShadow = 'none';
    }
}

function updateBrightnessPreview() {
    const br = document.getElementById('slider-br').value;
    document.getElementById('val-br').innerText = br + '%';
    updateColorPreview();
}

function sendBrightness() {
    const br = document.getElementById('slider-br').value;
    fetch(`/api/brightness?val=${br}`, { method: 'POST' })
        .then(response => {
            if (!response.ok) console.error("Error setting brightness");
        })
        .catch(err => console.error("Network error:", err));
}

function sendColor() {
    const r = document.getElementById('slider-r').value;
    const g = document.getElementById('slider-g').value;
    const b = document.getElementById('slider-b').value;
    
    fetch(`/api/color?r=${r}&g=${g}&b=${b}`, { method: 'POST' })
        .then(response => {
            if (!response.ok) console.error("Error setting color");
        })
        .catch(err => console.error("Network error:", err));
}

function togglePower() {
    fetch('/api/toggle', { method: 'POST' })
        .then(response => {
            if (response.ok) {
                fetchStatus(); // Одразу оновлюємо статус після натискання
            }
        })
        .catch(err => console.error("Network error:", err));
}

function toggleNightMode() {
    const isChecked = document.getElementById('night-mode-toggle').checked ? 1 : 0;
    fetch(`/api/nightmode?val=${isChecked}`, { method: 'POST' })
        .then(response => {
            if (!response.ok) console.error("Error setting night mode");
        })
        .catch(err => console.error("Network error:", err));
}

function updateUI(data) {
    if (isUpdating) return; // Не оновлюємо UI, якщо користувач тягне повзунок
    
    const btn = document.getElementById('power-btn');
    if (data.on) {
        btn.innerText = "ВИМКНУТИ";
        btn.className = "power-btn btn-on";
    } else {
        btn.innerText = "УВІМКНУТИ";
        btn.className = "power-btn btn-off";
    }
    
    document.getElementById('slider-r').value = data.r;
    document.getElementById('slider-g').value = data.g;
    document.getElementById('slider-b').value = data.b;
    document.getElementById('slider-br').value = data.brightness;
    document.getElementById('night-mode-toggle').checked = data.night_mode;
    
    updateBrightnessPreview();
    
    // Відображаємо тільки години та хвилини для часу
    const timeParts = data.time.split(':');
    if (timeParts.length >= 2) {
        document.getElementById('time-val').innerText = `${timeParts[0]}:${timeParts[1]}`;
    }
    
    document.getElementById('sync-val').innerText = data.synced ? "Так" : "Ні";
    document.getElementById('sync-val').style.color = data.synced ? "#28a745" : "#d73a49";
    
    document.getElementById('sunrise-val').innerText = data.sunrise;
    document.getElementById('sunset-val').innerText = data.sunset;
    document.getElementById('version-val').innerText = data.version;

    if (data.bat_perc !== undefined) {
        document.getElementById('bat-perc-val').innerText = data.bat_perc + "%";
        document.getElementById('bat-vol-val').innerText = data.bat_vol + " V";
        
        const batColor = data.bat_perc > 20 ? "#4caf50" : (data.bat_perc > 5 ? "#f39c12" : "#d73a49");
        document.getElementById('bat-perc-val').style.color = batColor;
    }
    
    const statusBadge = document.getElementById('connection-status');
    statusBadge.innerText = 'Онлайн';
    statusBadge.className = 'status-badge status-online';
}

function fetchStatus() {
    fetch('/api/status')
        .then(response => {
            if (!response.ok) throw new Error("Server response not ok");
            return response.json();
        })
        .then(data => updateUI(data))
        .catch(err => {
            console.error("Failed to fetch status:", err);
            const statusBadge = document.getElementById('connection-status');
            statusBadge.innerText = 'Офлайн';
            statusBadge.className = 'status-badge status-offline';
        });
}

// Запобігаємо конфліктам під час перетягування
document.querySelectorAll('.color-slider').forEach(slider => {
    slider.addEventListener('mousedown', () => isUpdating = true);
    slider.addEventListener('touchstart', () => isUpdating = true, {passive: true});
    
    slider.addEventListener('mouseup', () => {
        isUpdating = false;
        if (slider.id === 'slider-br') {
            sendBrightness();
        } else {
            sendColor();
        }
    });
    slider.addEventListener('touchend', () => {
        isUpdating = false;
        if (slider.id === 'slider-br') {
            sendBrightness();
        } else {
            sendColor();
        }
    });
});

// Ініціалізація
generatePresets();
updateBrightnessPreview();
fetchStatus();

// Автооновлення
setInterval(fetchStatus, 2000);
