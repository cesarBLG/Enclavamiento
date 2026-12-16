"""Anulación de ``ItinerariosDesviada`` en señales a directa del trayecto.

Una señal no puede tener ``ItinerariosDesviada`` si, recorriendo la vía
hacia atrás desde ella por la directa (pin 0) de todas las agujas, se
llega a una sección de trayecto: la señal está en la vía directa que viene
del trayecto.

Hacia atrás, en una aguja tomada por la punta se sigue por el pin 0; si se
llega a ella por el talón, sólo se continúa si se entra por el pin 0. En un
cruzamiento se conserva el pin.

Trabaja sobre los diccionarios JSON de las dependencias, de modo que lo
usan tanto el editor (export.py) como tdb2ence.
"""

try:
    from topology import connections_by_side, normalize_connection
except ImportError:
    from editor.src.topology import connections_by_side, normalize_connection


OPUESTO = {"Par": "Impar", "Impar": "Par"}


def anular_desviadas_trayecto(dependencias, max_secciones=200):
    """Quita ``ItinerariosDesviada`` de las señales de ``dependencias`` (dep -> config)
    que están a directa de una sección de trayecto, mirando hacia atrás."""
    conexiones = {}

    def seccion(clave):
        return dependencias[clave[0]]["Secciones"][clave[1]]

    def existe(clave):
        return clave[1] in ((dependencias.get(clave[0]) or {}).get("Secciones") or {})

    def lados_seccion(clave):
        if clave not in conexiones:
            conexiones[clave] = connections_by_side(seccion(clave), clave[0])
        return conexiones[clave]

    def resolver(dep, ref, lado):
        """(clave de sección, lado en esa sección) de una referencia, o None."""
        conexion = normalize_connection(ref, dep)
        if conexion is None:
            return None
        clave = tuple(conexion["Id"].split(":", 1))
        if not existe(clave):
            return None
        return clave, (OPUESTO[lado] if conexion["InvertirParidad"] else lado)

    # Secciones de trayecto: con bloqueo asociado, Trayecto, o CV de un bloqueo.
    trayecto = set()
    for dep, datos in dependencias.items():
        for b in datos.get("Bloqueos") or []:
            for ref in b.get("CVs") or []:
                r = resolver(dep, ref, "Par")
                if r is not None:
                    trayecto.add(r[0])

    def es_trayecto(clave):
        js = seccion(clave)
        return clave in trayecto or js.get("Trayecto", "Bloqueo" in js)

    def siguiente(clave, pin, lado):
        """Sección contigua al salir de ``clave`` por ``pin`` hacia ``lado``:
        (sección, pin de entrada, lado), o None."""
        salidas = lados_seccion(clave)[lado]
        if pin >= len(salidas) or salidas[pin] is None:
            return None
        r = resolver(clave[0], salidas[pin], lado)
        if r is None:
            return None
        clave2, lado2 = r
        for p2, c2 in enumerate(lados_seccion(clave2)[OPUESTO[lado2]]):
            if c2 is not None and tuple(c2["Id"].split(":", 1)) == clave:
                return clave2, p2, lado2
        return None

    def trayecto_a_directa(clave, pin, lado):
        """Si desde la señal en la entrada ``pin`` de ``clave`` (mirando a
        ``lado``) se llega hacia atrás a directa a una sección de trayecto."""
        # Se sale de la sección de la señal por el pin en el que está.
        actual = siguiente(clave, pin, OPUESTO[lado])
        vistos = set()
        while actual is not None and len(vistos) <= max_secciones:
            clave, pin, atras = actual
            if (clave, atras) in vistos:
                return False
            vistos.add((clave, atras))
            if es_trayecto(clave):
                return True
            conex = lados_seccion(clave)
            salidas, entradas = conex[atras], conex[OPUESTO[atras]]
            if len(salidas) > 1 and len(entradas) > 1:
                salida = pin  # cruzamiento
            elif len(entradas) > 1:
                if pin != 0:
                    return False  # aguja talonada por la desviada
                salida = 0
            else:
                salida = 0  # aguja tomada por la punta, o sección lineal
            actual = siguiente(clave, salida, atras)
        return False

    for dep, datos in dependencias.items():
        for s in (datos.get("Señales") or {}).values():
            if not s.get("ItinerariosDesviada") or s.get("Lado") not in OPUESTO:
                continue
            r = resolver(dep, s.get("Sección"), s["Lado"])
            if r is None:
                continue
            if trayecto_a_directa(r[0], s.get("Pin", 0), r[1]):
                s.pop("ItinerariosDesviada")
