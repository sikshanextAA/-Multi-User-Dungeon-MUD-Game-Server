const net = require('net');

const PORT = 4001;

// --- Game World ---
const world = {
    1: {
        name: "The Ethereal Lobby",
        description: "You are floating in a lobby of pure light. A shimmering portal hums to the east.",
        exits: { east: 2 }
    },
    2: {
        name: "The Whispering Library",
        description: "Ancient tomes line the walls, their pages rustling with forgotten secrets. The portal is back to the west.",
        exits: { west: 1 }
    }
};

// --- Server State ---
const clients = [];

// --- Server Logic ---
const server = net.createServer(socket => {
    // New Client Connection
    const clientId = clients.length + 1;
    socket.clientId = clientId;
    socket.name = `Player${clientId}`;
    socket.roomId = 1; // Start in the lobby
    
    clients.push(socket);
    console.log(`${socket.name} has connected.`);
    
    socket.write(`Welcome to the Node.js MUD, ${socket.name}!\n`);
    broadcast(`${socket.name} has entered the realm.\n`, socket);
    
    // Send initial room description
    handleCommand(socket, 'look');

    // Handle incoming data
    socket.on('data', data => {
        const command = data.toString().trim();
        if (command) {
            handleCommand(socket, command);
        }
    });

    // Handle client disconnect
    socket.on('end', () => {
        console.log(`${socket.name} has disconnected.`);
        clients.splice(clients.indexOf(socket), 1);
        broadcast(`${socket.name} has left the realm.\n`, socket);
    });
    
    socket.on('error', err => {
        console.log(`Error from ${socket.name}: ${err.message}`);
    });
});

function broadcast(message, sender) {
    clients.forEach(client => {
        if (client !== sender) {
            client.write(message);
        }
    });
}

function handleCommand(socket, commandLine) {
    const [command, ...args] = commandLine.split(' ');
    const room = world[socket.roomId];

    switch (command.toLowerCase()) {
        case 'look':
            socket.write(`\n--- ${room.name} ---\n`);
            socket.write(`${room.description}\n`);
            socket.write(`Exits: ${Object.keys(room.exits).join(', ')}\n`);
            break;
            
        case 'say':
            const message = args.join(' ');
            if (message) {
                socket.write(`You say: ${message}\n`);
                broadcast(`${socket.name} says: ${message}\n`, socket);
            } else {
                socket.write("Say what?\n");
            }
            break;
            
        case 'go':
            const direction = args[0];
            if (room.exits[direction]) {
                socket.roomId = room.exits[direction];
                handleCommand(socket, 'look');
            } else {
                socket.write("You can't go that way.\n");
            }
            break;
            
        default:
            socket.write("Unknown command.\n");
    }
    socket.write("> "); // Prompt for next command
}

server.listen(PORT, () => {
    console.log(`Node.js MUD server listening on port ${PORT}`);
});