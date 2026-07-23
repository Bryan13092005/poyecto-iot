const express = require("express");
const router = express.Router();
const comederoController = require("../controllers/comedero.controller");

// ---------- Rutas que llama el ESP32 ----------
router.post("/datos", comederoController.recibirDatos);
router.post("/datosComida", comederoController.recibirDatosComida);
router.get("/comando", comederoController.obtenerComando);
router.post("/confirmar", comederoController.confirmarAlimentacion);
router.post("/confirmarReset", comederoController.confirmarReset);

// ---------- Rutas para tu app/web/dashboard ----------
router.get("/estado", comederoController.getEstado);
router.post("/alimentar", comederoController.alimentar);
router.post("/reset", comederoController.reset);

module.exports = router;