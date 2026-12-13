# Complementos de Andromeda

El navegador base no incluye estas funciones. Se instalan y activan desde
**Configuración → Complementos** (`andromeda://settings/#complementos`).

## Servidor de desarrollo local (planificado para M31 beta)

Un servidor integrado para probar proyectos web sin salir del navegador, desde las
opciones de desarrollador:

- **HTML/PHP**: servidor PHP con raíz de documentos configurable.
- **MySQL/MariaDB**: base de datos local administrada por el complemento, con su propio
  directorio de datos dentro del perfil.
- **Vue / Node**: ejecuta `npm run dev` (Vite) del proyecto y abre la vista previa.
- Panel con el estado de los servicios, los registros (logs) y los puertos.

Diseño previsto: el complemento lanza y supervisa procesos externos (`php`, `mariadbd`,
`node`) como hijos del navegador. Se comunica con la interfaz a través del puente
`andromeda://`, y al cerrar el navegador detiene todos los servicios.

## Tailscale (planificado para M31 beta)

- Ver el estado de la conexión y los dispositivos de la tailnet.
- Publicar el servidor local en la tailnet con `tailscale serve`, y opcionalmente en
  Internet con `tailscale funnel`.
- Abrir servicios de otros dispositivos de la red privada (`*.ts.net`).

Usa el cliente `tailscale` instalado en el sistema. Las direcciones de Tailscale
(100.64.0.0/10 y `*.ts.net`) quedan fuera del modo solo HTTPS.
