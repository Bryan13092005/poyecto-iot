// Detectar si estamos en entorno local para usar la URL correcta
const esLocal = window.location.hostname === 'localhost' ||
                window.location.hostname === '127.0.0.1' ||
                window.location.hostname.startsWith('192.168.');
const apiUrl = import.meta.env.VITE_BASE_URL ||
  (esLocal ? 'http://localhost:3000/api' : 'https://proyecto-comedero-vert.vercel.app/api');

const CAPACIDAD_TOTAL = 8; // Debe coincidir con CAPACIDAD_TOTAL del backend

async function actualizarDatos() {
  try {
    const res = await fetch(`${apiUrl}/estado`);
    if (!res.ok) throw new Error('Error del servidor');

    const data = await res.json();

    document.getElementById('comida').textContent = data.comida + "%";
    document.getElementById('agua').textContent = data.agua + "%";
    document.getElementById('entregadas').textContent = data.porcionesEntregadas;
    document.getElementById('disponibles').textContent = data.porcionesDisponibles;

    document.getElementById('ledComida').style.color =
      data.comida >= 75 ? '#4CAF50' : (data.comida >= 50 ? '#FF9800' : '#f44336');

    document.getElementById('ledAgua').style.color =
      data.agua >= 75 ? '#4CAF50' : (data.agua >= 50 ? '#FF9800' : '#f44336');

  } catch (error) {
    console.error("Error al obtener datos:", error);
  }
}

/**
 * Refresca el estado varias veces seguidas tras una acción (dar comida / reset).
 * El backend solo levanta una bandera que el ESP32 confirma en su siguiente
 * ciclo de polling (hasta ~1s), así que un solo refresh inmediato puede
 * mostrar el valor todavía viejo.
 */
function refrescarConReintentos(veces = 4, intervaloMs = 800) {
  let i = 0;
  const id = setInterval(() => {
    actualizarDatos();
    i++;
    if (i >= veces) clearInterval(id);
  }, intervaloMs);
}

function setBotonesHabilitados(habilitados) {
  const btnComida = document.getElementById('btnDarComida');
  const btnReset = document.getElementById('btnReset');
  if (btnComida) btnComida.disabled = !habilitados;
  if (btnReset) btnReset.disabled = !habilitados;
}

async function darComida() {
  setBotonesHabilitados(false);
  try {
    const res = await fetch(`${apiUrl}/alimentar`, { method: 'POST' });
    const data = await res.json();
    if (res.ok) {
      alert("Comando enviado al comedero, la porción se entregará en unos segundos");
      refrescarConReintentos();
    } else {
      alert(data.error || "No se pudo enviar el comando");
    }
  } catch (error) {
    console.error("Error al dar comida:", error);
    alert("No se pudo conectar con el servidor");
  } finally {
    setBotonesHabilitados(true);
  }
}

async function resetEstados() {
  setBotonesHabilitados(false);
  try {
    const res = await fetch(`${apiUrl}/reset`, { method: 'POST' });
    const data = await res.json();
    if (res.ok) {
      alert(`Comando de reset enviado. Los contadores volverán a 0 entregadas / ${CAPACIDAD_TOTAL} disponibles en unos segundos`);
      refrescarConReintentos();
    } else {
      alert(data.error || "Error al resetear");
    }
  } catch (error) {
    console.error("Error al resetear:", error);
    alert("No se pudo conectar con el servidor");
  } finally {
    setBotonesHabilitados(true);
  }
}

// Event Listeners
document.addEventListener('DOMContentLoaded', () => {
  const btnComida = document.getElementById('btnDarComida');
  const btnReset = document.getElementById('btnReset');
  if (btnReset) btnReset.addEventListener('click', resetEstados);
  if (btnComida) btnComida.addEventListener('click', darComida);
});

// Actualizar datos
setInterval(actualizarDatos, 1000);
actualizarDatos();