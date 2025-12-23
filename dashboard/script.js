// --- CONFIGURATION ---
// IMPORTANT: Replace with your details!
//  const WEBSOCKET_URL = "ws://10.46.234.63:8080";; // Use "ws://YOUR_SERVER_IP:8080" if not on the same machine
const THINGSPEAK_CHANNEL_ID = '3038308';
const THINGSPEAK_READ_API_KEY = '6LQ29X7MC22135JW';
const THINGSPEAK_UPDATE_INTERVAL = 20000; // 20 seconds
const MAX_DATA_POINTS = 100; // Max points to show on real-time charts

// --- DOM ELEMENTS ---
const statusIndicator = document.getElementById('status-indicator');
const tempValueEl = document.getElementById('tempValue');
const spo2ValueEl = document.getElementById('spo2Value');

// --- CHART SETUP ---
function createRealtimeChart(canvasId, label, color) {
    const ctx = document.getElementById(canvasId).getContext('2d');
    return new Chart(ctx, {
        type: 'line',
        data: {
            labels: [],
            datasets: [{
                label: label,
                data: [],
                borderColor: color,
                borderWidth: 2,
                pointRadius: 0, // Hide points for a smooth line
                fill: false,
                tension: 0.4 // Smoothen the line
            }]
        },
        options: {
            animation: false,
            scales: {
                x: { display: false },
                y: { beginAtZero: true }
            }
        }
    });
}

const ecgChart = createRealtimeChart('ecgChart', 'ECG Value', 'rgba(255, 99, 132, 1)');
const emgChart = createRealtimeChart('emgChart', 'EMG Value', 'rgba(54, 162, 235, 1)');

function addDataToChart(chart, data) {
    chart.data.labels.push(new Date().toLocaleTimeString());
    chart.data.datasets[0].data.push(data);
    if (chart.data.labels.length > MAX_DATA_POINTS) {
        chart.data.labels.shift();
        chart.data.datasets[0].data.shift();
    }
    chart.update();
}

// --- WEBSOCKET CONNECTION ---
const socket = new WebSocket(WEBSOCKET_URL);

socket.onopen = (event) => {
    console.log("Connected to WebSocket server!");
    statusIndicator.className = 'connected';
};

socket.onmessage = (event) => {
    const data = JSON.parse(event.data);
    if (data.ecg !== undefined) {
        addDataToChart(ecgChart, data.ecg);
    }
    if (data.emg !== undefined) {
        addDataToChart(emgChart, data.emg);
    }
};

socket.onclose = (event) => {
    console.log("WebSocket connection closed.");
    statusIndicator.className = 'disconnected';
};

socket.onerror = (error) => {
    console.error("WebSocket error:", error);
    statusIndicator.className = 'disconnected';
};

// --- THINGSPEAK DATA FETCHING ---
async function fetchThingSpeakData() {
    if (!THINGSPEAK_CHANNEL_ID || !THINGSPEAK_READ_API_KEY) return;
    const url = `https://api.thingspeak.com/channels/${THINGSPEAK_CHANNEL_ID}/feeds/last.json?api_key=${THINGSPEAK_READ_API_KEY}`;
    try {
        const response = await fetch(url);
        const data = await response.json();
        if (data.field1) { // Assuming field1 is Temperature
            tempValueEl.textContent = `${parseFloat(data.field1).toFixed(1)} °C`;
        }
        if (data.field2) { // Assuming field2 is SpO2
            spo2ValueEl.textContent = `${parseInt(data.field2)} %`;
        }
    } catch (error) {
        console.error("Error fetching data from ThingSpeak:", error);
    }
}

// Initial fetch and then fetch every interval
fetchThingSpeakData();
setInterval(fetchThingSpeakData, THINGSPEAK_UPDATE_INTERVAL);