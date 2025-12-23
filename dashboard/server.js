const { WebSocketServer } = require('ws');

// Create a WebSocket server on port 8080.
const wss = new WebSocketServer({ port: 8080 });

console.log('✅ WebSocket server started on port 8080');
console.log('Waiting for connections from your ESP32 and dashboard...');

// This will run whenever a new client connects.
wss.on('connection', function connection(ws) {
  console.log('- A new client has connected!');

  // This will run when the server receives a message from any client.
  ws.on('message', function message(data) {
    // We simply broadcast the received data to all other connected clients.
    wss.clients.forEach(function each(client) {
      if (client !== ws && client.readyState === ws.OPEN) {
        client.send(data.toString());
      }
    });
  });

  ws.on('close', () => {
    console.log('- A client has disconnected.');
  });

  ws.on('error', (error) => {
    console.error('WebSocket error observed:', error);
  });
});