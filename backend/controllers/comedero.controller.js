//const supabase = require('../supabase'); // TODO: si aún no lo usas para persistencia, puedes quitar este import

// Estado global en memoria para el comedero IoT
const CAPACIDAD_TOTAL = 8; // Total de porciones disponibles cuando el comedero está lleno

let estado = {
  comida: 0,
  agua: 0,
  porcionesEntregadas: 0,
  porcionesDisponibles: CAPACIDAD_TOTAL,
  ultimaActualizacion: null
};

// Banderas que el ESP32 consulta vía /comando (patrón: se ponen en true desde
// una ruta "solicitar...", y se apagan cuando el ESP32 confirma la acción)
let comandoPendiente = false; // alimentar
let resetPendiente = false;   // reset de contadores

/**
 * Recalcula porcionesDisponibles a partir de porcionesEntregadas,
 * usando CAPACIDAD_TOTAL como techo. Evita restar el acumulado varias veces.
 */
function sincronizarPorciones(porcionesEntregadas) {
  const entregadas = Math.max(0, Math.min(porcionesEntregadas, CAPACIDAD_TOTAL));
  estado.porcionesEntregadas = entregadas;
  estado.porcionesDisponibles = CAPACIDAD_TOTAL - entregadas;
}

/**
 * Obtener el estado actual del comedero.
 */
const getEstado = async (req, res) => {
  try {
    res.json(estado);
  } catch (err) {
    return res.status(500).json({ error: 'Error interno del servidor.' });
  }
};

/**
 * Recibir datos desde el ESP32 (telemetría periódica).
 */
const recibirDatos = async (req, res) => {
  try {
    const { comida, agua, porcionesEntregadas } = req.body;

    if (comida !== undefined) estado.comida = Math.max(0, Math.min(100, comida));
    if (agua !== undefined) estado.agua = Math.max(0, Math.min(100, agua));
    if (porcionesEntregadas !== undefined && porcionesEntregadas >= 0) {
      sincronizarPorciones(porcionesEntregadas);
    }

    estado.ultimaActualizacion = new Date();
    console.log("📡 Datos recibidos del ESP32:", estado);

    res.json({ success: true, message: "Datos recibidos correctamente" });
  } catch (err) {
    return res.status(500).json({ error: 'Error interno del servidor.' });
  }
};

/**
 * Recibir solo el contador de porciones entregadas.
 */
const recibirDatosComida = async (req, res) => {
  try {
    const { porcionesEntregadas } = req.body;
    if (porcionesEntregadas !== undefined && porcionesEntregadas >= 0) {
      sincronizarPorciones(porcionesEntregadas);
    }

    estado.ultimaActualizacion = new Date();
    console.log("📡 Datos recibidos del ESP32:", estado);

    res.json({ success: true, message: "Datos recibidos correctamente" });
  } catch (err) {
    return res.status(500).json({ error: 'Error interno del servidor.' });
  }
};

/**
 * Entregar una porción de comida manualmente (la solicita la app/web).
 */
const alimentar = async (req, res) => {
  try {
    if (estado.porcionesDisponibles <= 0) {
      return res.status(400).json({
        success: false,
        error: "No hay porciones disponibles"
      });
    }

    // Avisar al ESP32 que debe alimentar
    comandoPendiente = true;

    console.log("🦴 Solicitud de alimentación enviada al ESP32");

    res.json({
      success: true,
      message: "Comando enviado al ESP32"
    });
  } catch (err) {
    return res.status(500).json({
      error: "Error interno del servidor."
    });
  }
};

/**
 * El ESP32 consulta esto cada 1s para saber si debe alimentar o resetear.
 * Las banderas se apagan solas una vez que el ESP32 confirma la acción
 * (ver confirmarAlimentacion / confirmarReset), no aquí, para no perder
 * el comando si la confirmación falla por red.
 */
const obtenerComando = (req, res) => {
  res.json({
    alimentar: comandoPendiente,
    reset: resetPendiente
  });
};

/**
 * El ESP32 confirma que ya abrió el motor y entregó la porción.
 */
const confirmarAlimentacion = (req, res) => {
  sincronizarPorciones(estado.porcionesEntregadas + 1);
  comandoPendiente = false;

  console.log("✅ Alimentación confirmada por el ESP32");

  res.json({ success: true, estado });
};

/**
 * Solicitar el reset de contadores (lo llama la app/web).
 * Solo levanta la bandera; el reset real de estado se confirma
 * cuando el ESP32 avisa que ya reinició su contador local.
 */
const reset = async (req, res) => {
  try {
    resetPendiente = true;

    console.log("🔄 Reset solicitado, esperando confirmación del ESP32");
    res.json({
      success: true,
      message: "Comando de reset enviado al ESP32"
    });
  } catch (err) {
    return res.status(500).json({ error: 'Error interno del servidor al resetear.' });
  }
};

/**
 * El ESP32 confirma que ya reinició su contador local de porciones.
 */
const confirmarReset = (req, res) => {
  estado.porcionesEntregadas = 0;
  estado.porcionesDisponibles = CAPACIDAD_TOTAL;
  estado.ultimaActualizacion = new Date();
  resetPendiente = false;

  console.log("✅ Reset confirmado por el ESP32:", estado);

  res.json({ success: true, estado });
};

module.exports = {
  getEstado,
  recibirDatos,
  alimentar,
  reset,
  obtenerComando,
  confirmarAlimentacion,
  confirmarReset,
  recibirDatosComida
};