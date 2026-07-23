require('dotenv').config();
const express = require('express');
const cors = require('cors');
const http = require('http');

// Importar rutas
const userRoutes = require('./routes/comedero.routes');

const app = express();
const PORT = process.env.PORT || 3000;
const server = http.createServer(app);

// Middlewares globales
app.use(cors()); 
app.use(express.json()); 

// Ruta raíz y diagnóstico
app.get('/api/health', (req, res) => {
    res.json({ message: "Servidor de IoT activo." });
});

// Registro de rutas de la API
app.use('/api', userRoutes);

// Middleware para capturar rutas no encontradas (404)
app.use((req, res, next) => {
    res.status(404).json({ error: `Ruta no encontrada: ${req.originalUrl}` });
});

// Middleware de manejo de errores global
app.use((err, req, res, next) => {
    console.error('Error no controlado:', err.stack);
    res.status(500).json({ error: 'Ocurrió un error interno en el servidor.' });
});

// Levantar el servidor
server.listen(PORT, () => {
    console.log(`Servidor corriendo en el puerto ${PORT}`);
});

module.exports = app;
