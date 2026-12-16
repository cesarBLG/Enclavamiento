#!/usr/bin/env python3
"""Genera rutas de una dependencia a partir de su topología.

Ejemplo:
    python3 utils/generar_rutas.py dist/villalba.json \
        --dependencia VG \
        --inicios E1,E3 \
        --destinos 'S1/1:CV1,S1/3:CV3' \
        --tipos Itinerario,Rebase

Cada destino se expresa como ``id_destino:id_seccion_fin``. La salida es
únicamente un array JSON, listo para copiar dentro de ``Rutas``.
"""

import argparse
import json
import sys
from collections import defaultdict, deque
from pathlib import Path
from functools import partial
try:
    from topology import connections_by_side, normalize_connection
except ImportError:
    from editor.src.topology import connections_by_side, normalize_connection


def parsear_lista(texto, nombre):
    valores = [valor.strip() for valor in texto.split(",") if valor.strip()]
    if not valores:
        raise ValueError(f"La lista {nombre} no puede estar vacía")
    return valores


def parsear_destinos(texto):
    destinos = []
    for elemento in parsear_lista(texto, "destinos"):
        if ":" not in elemento:
            raise ValueError(
                f"Destino inválido {elemento!r}; usa id_destino:id_seccion_fin"
            )
        destino, fin = elemento.split(":", 1)
        if not destino or not fin:
            raise ValueError(
                f"Destino inválido {elemento!r}; usa id_destino:id_seccion_fin"
            )
        destinos.append((destino, fin))
    return destinos


def referencia_id(referencia, dependencia):
    normalizada = normalize_connection(referencia, dependencia)
    if normalizada is None:
        return None
    return normalizada["Id"]


def conexiones_seccion(seccion, lado, dependencia):
    """Devuelve pares (sección cualificada, pin), conservando el orden."""
    referencias = connections_by_side(seccion, dependencia)[lado]
    resultado = []
    for pin, referencia in enumerate(referencias):
        ident = referencia_id(referencia, dependencia)
        if ident is not None:
            resultado.append((ident, pin))
    return resultado


def salidas_desde(seccion, lado, dependencia, previa=None, pin_entrada=0):
    """conexiones_seccion hacia lado, habiendo entrado desde previa (sección
    cualificada) o, sin previa (la sección de la señal de inicio), por
    pin_entrada (su Pin). Un Cruzamiento solo se atraviesa en recto: la
    salida es la del mismo pin que la entrada por el lado opuesto
    (Conexiones Par[i] con Impar[i])."""
    salidas = conexiones_seccion(seccion, lado, dependencia)
    if seccion.get("Tipo") != "Cruzamiento":
        return salidas
    if previa is None:
        return [(vecino, pin) for vecino, pin in salidas if pin == pin_entrada]
    entradas = conexiones_seccion(seccion, "Par" if lado == "Impar" else "Impar", dependencia)
    pines = {pin for vecino, pin in entradas if vecino == previa}
    return [(vecino, pin) for vecino, pin in salidas if pin in pines]


def construir_ruta(dependencia_id, dependencia, inicio, fin, dependencias=None, camino_esperado=None):
    if dependencias is None:
        dependencias = {dependencia_id: dependencia}
    senales = dependencia.get("Señales", {})
    if inicio not in senales:
        raise ValueError(f"No existe la señal de inicio {inicio!r}")

    señal = senales[inicio]
    origen = referencia_id(señal.get("Sección"), dependencia_id)
    lado = señal.get("Lado")
    if origen is None:
        raise ValueError(f"La señal {inicio!r} referencia una sección inválida")
    if lado not in ("Par", "Impar"):
        raise ValueError(f"La señal {inicio!r} no tiene un Lado Par o Impar")
    destino = referencia_id(fin, dependencia_id)
    if destino is None:
        raise ValueError(f"La sección final {fin!r} es inválida")
    destino_dep, destino_id = destino.split(":", 1)
    if destino_dep not in dependencias or destino_id not in dependencias[destino_dep].get("Secciones", {}):
        raise ValueError(f"No existe la sección final {fin!r}")

    # Cada estado registra la sección actual, el sentido de marcha y la anterior.
    # En las agujas se prueban las salidas existentes hasta encontrar el destino.
    # FIXME: calcular seccion previa, sabiendo que el pin de entrada a origen está en señal["Pin"] (por defecto 0)
    origen_dep, origen_id = origen.split(":", 1)
    inicial = (origen_dep, origen_id, lado, None, None, None)
    anteriores = {inicial: None}
    cola = deque([inicial])
    final_estado = None
    while cola:
        dep_actual, actual, dir_marcha, previa_dep, previa, pin_entrada = cola.popleft()
        if f"{dep_actual}:{actual}" == destino:
            final_estado = (dep_actual, actual, dir_marcha, previa_dep, previa, pin_entrada)
            break
        secciones = dependencias[dep_actual].get("Secciones", {})
        seccion = secciones[actual]
        salidas = salidas_desde(seccion, dir_marcha, dep_actual,
                                f"{previa_dep}:{previa}" if previa is not None else None,
                                señal.get("Pin", 0))
        entradas = conexiones_seccion(seccion, "Par" if dir_marcha == "Impar" else "Impar", dep_actual)
        pin_in = señal.get("Pin", 0) if previa is None else next(
            (pin for vecino, pin in entradas if vecino == f"{previa_dep}:{previa}"), None
        )
        for siguiente, pin_out in salidas:
            siguiente_dep, siguiente_id = siguiente.split(":", 1)
            if siguiente_dep not in dependencias or siguiente_id not in dependencias[siguiente_dep].get("Secciones", {}):
                continue
            # La paridad puede invertirse en conexiones declaradas como objeto.
            refs = connections_by_side(seccion, dep_actual)[dir_marcha]
            ref_salida = refs[pin_out] if pin_out < len(refs) else None
            invierte = ref_salida.get("InvertirParidad", False) if isinstance(ref_salida, dict) else False
            siguiente_dir = ("Par" if dir_marcha == "Impar" else "Impar") if invierte else dir_marcha
            estado = (siguiente_dep, siguiente_id, siguiente_dir, dep_actual, actual, pin_out)
            if estado not in anteriores:
                anteriores[estado] = ((dep_actual, actual, dir_marcha, previa_dep, previa, pin_entrada), pin_in, pin_out)
                cola.append(estado)

    if final_estado is None:
        raise ValueError(
            f"No hay camino topológico desde {inicio!r} ({origen}) hasta {fin!r}"
        )

    estados = []
    estado = final_estado
    while estado is not None:
        estados.append(estado)
        registro = anteriores[estado]
        estado = registro[0] if registro is not None else None
    estados.reverse()

    # Para destinos automáticos usamos el mismo camino que alcanzó la señal.
    # Buscar de nuevo solo por sección de fin podía elegir otra rama de una aguja.
    if camino_esperado is not None:
        if not camino_esperado or camino_esperado[0] != origen or camino_esperado[-1] != destino:
            raise ValueError("El camino esperado no coincide con el origen y el fin")
        estados = []
        direccion = lado
        previa_dep = previa = None
        for indice, referencia in enumerate(camino_esperado):
            dep_actual, actual = referencia.split(":", 1)
            if dep_actual not in dependencias or actual not in dependencias[dep_actual].get("Secciones", {}):
                raise ValueError(f"Sección no válida en el camino: {referencia}")
            estados.append((dep_actual, actual, direccion, previa_dep, previa, None))
            if indice + 1 == len(camino_esperado):
                continue
            seccion = dependencias[dep_actual]["Secciones"][actual]
            siguiente = camino_esperado[indice + 1]
            conexiones = conexiones_seccion(seccion, direccion, dep_actual)
            pin = next((pin for vecino, pin in conexiones if vecino == siguiente), None)
            if pin is None:
                raise ValueError(f"El camino no conecta {referencia} con {siguiente}")
            refs = connections_by_side(seccion, dep_actual)[direccion]
            ref = refs[pin] if pin < len(refs) else None
            invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
            previa_dep, previa = dep_actual, actual
            if invierte:
                direccion = "Par" if direccion == "Impar" else "Impar"

    posiciones = {}
    for indice, estado in enumerate(estados):
        seccion_dep, seccion_id, dir_actual, previa_dep, previa, _ = estado
        seccion = dependencias[seccion_dep]["Secciones"][seccion_id]
        if seccion.get("Tipo") != "Aguja":
            continue
        in_lado = "Par" if dir_actual == "Impar" else "Impar"
        entradas = conexiones_seccion(seccion, in_lado, seccion_dep)
        salidas = conexiones_seccion(seccion, dir_actual, seccion_dep)
        pin_in = señal.get("Pin", 0) if previa is None else next(
            (pin for vecino, pin in entradas if vecino == f"{previa_dep}:{previa}"), None
        )
        siguiente_estado = estados[indice + 1] if indice + 1 < len(estados) else None
        if siguiente_estado is None:
            pin_out = 0
        else:
            siguiente_dep, siguiente_id = siguiente_estado[0], siguiente_estado[1]
            pin_out = next((pin for vecino, pin in salidas if vecino == f"{siguiente_dep}:{siguiente_id}"), None)
        if pin_in is None or pin_out is None:
            raise ValueError(f"No se pudieron determinar los pines de la aguja {seccion_id}")
        # lados<int> se serializa como [Par, Impar].
        pines = {"Par": 0, "Impar": 0}
        pines[in_lado] = pin_in
        pines[dir_actual] = pin_out
        posicion_id = seccion_id if seccion_dep == dependencia_id else f"{seccion_dep}:{seccion_id}"
        posiciones[posicion_id] = [pines["Par"], pines["Impar"]]

    return posiciones


def generar(dependencia_id, dependencia, inicios, destinos, tipos, params_ruta=None, dependencias=None):
    rutas = []
    for inicio in inicios:
        for destino, fin in destinos:
            posiciones = construir_ruta(dependencia_id, dependencia, inicio, fin, dependencias)
            for tipo in tipos:
                ruta = {
                    "Inicio": inicio,
                    "Tipo": tipo,
                    "Destino": destino,
                    "SecciónFin": fin,
                }
                if posiciones:
                    ruta["PosiciónAparatos"] = posiciones
                if params_ruta:
                    ruta.update(**params_ruta)
                rutas.append(ruta)
    return rutas


def señales_liberacion(dependencia_id, dependencia):
    """Salidas que protegen directamente el primer CV de trayecto de un
    Bloqueo, sin agujas entre ellas y el trayecto. Ninguna ruta parte de
    ellas ni termina en ellas: son la SeñalLiberación de las rutas hacia el
    bloqueo. Su Sección puede ser de la dependencia vecina (no controlada).
    """
    primeros = {
        referencia_id(b["CVs"][0], dependencia_id)
        for b in dependencia.get("Bloqueos", []) if b.get("CVs")
    }
    return {
        sid for sid, s in dependencia.get("Señales", {}).items()
        if s.get("Tipo") == "Salida" and not s.get("ERTMS")
        and referencia_id(s.get("Sección"), dependencia_id) in primeros
    }


def generar_automaticas(dependencia_id, dependencia, dependencias=None):
    """Genera rutas sencillas según las señales y conexiones de la dependencia."""
    dependencias = dependencias or {dependencia_id: dependencia}
    # Las pantallas ERTMS no inician, terminan ni cortan rutas: se atraviesan.
    señales = {sid: s for sid, s in dependencia.get("Señales", {}).items() if not s.get("ERTMS")}
    destinos_cfg = dependencia.get("DestinosRuta", {})
    secciones = dependencia.get("Secciones", {})
    resultado, vistos = [], set()
    caminos_ruta = []  # camino de cada ruta de resultado, en el mismo orden
    liberacion = señales_liberacion(dependencia_id, dependencia)

    def nombre_seccion(ref):
        dep, ident = ref.split(":", 1)
        return ident if dep == dependencia_id else ref

    def obtener_seccion(ref):
        dep, ident = ref.split(":", 1) if ":" in ref else (dependencia_id, ref)
        return dependencias.get(dep, {}).get("Secciones", {}).get(ident, {})

    def seccion_protegida(señal):
        seccion = referencia_id(señal.get("Sección"), dependencia_id)
        if seccion is None or señal.get("Lado") not in ("Par", "Impar"):
            return None
        dep_sec, id_sec = seccion.split(":", 1)
        pin = señal.get("Pin", 0)
        entradas = conexiones_seccion(
            dependencias.get(dep_sec, {}).get("Secciones", {}).get(id_sec, {}),
            "Par" if señal["Lado"] == "Impar" else "Impar",
            dep_sec,
        )
        return next((vecino for vecino, num_pin in entradas if num_pin == pin), None)

    def recorrido(inicio, tipos_parada):
        sig = señales[inicio]
        origen = referencia_id(sig.get("Sección"), dependencia_id)
        lado = sig.get("Lado")
        if origen is None or lado not in ("Par", "Impar"):
            return []
        # Se enumeran todos los caminos simples: entre dos señales puede haber
        # varios, y se elige entre ellos por número de agujas a desviada.
        cola = deque([(origen, lado, [])])
        encontrados = []
        while cola:
            actual, direccion, camino = cola.popleft()
            nuevo_camino = camino + [actual]
            dep_act, id_act = actual.split(":", 1)
            # El primer tramo comienza en la sección bajo la señal de inicio.
            if actual != origen:
                coincidentes = [
                    (sid, s) for sid, s in señales.items()
                    if s.get("Tipo") in tipos_parada
                    and referencia_id(s.get("Sección"), dependencia_id) == actual
                    and s.get("Lado") == direccion and sid != inicio
                    and camino
                    and any(
                        vecino == camino[-1] and pin == s.get("Pin", 0)
                        for vecino, pin in conexiones_seccion(
                            dependencias[dep_act]["Secciones"][id_act],
                            "Par" if direccion == "Impar" else "Impar",
                            dep_act,
                        )
                    )
                ]
                if coincidentes:
                    encontrados.extend((sid, actual, nuevo_camino) for sid, _ in coincidentes)
                    continue
            seccion = dependencias[dep_act].get("Secciones", {}).get(id_act, {})
            for siguiente, pin in salidas_desde(seccion, direccion, dep_act, camino[-1] if camino else None,
                                                 sig.get("Pin", 0)):
                if siguiente in nuevo_camino:
                    continue
                dnext, inext = siguiente.split(":", 1)
                if dnext not in dependencias or inext not in dependencias[dnext].get("Secciones", {}):
                    continue
                refs = connections_by_side(seccion, dep_act)[direccion]
                ref = refs[pin] if pin < len(refs) else None
                invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
                dir_next = ("Par" if direccion == "Impar" else "Impar") if invierte else direccion
                cola.append((siguiente, dir_next, nuevo_camino))
        return encontrados

    def recorrido_bloqueo(inicio, secciones_objetivo, lado_bloqueo, admite_origen=False):
        """Alcanza secciones objetivo sin atravesar otra Salida.

        Con admite_origen, la sección de la señal de inicio también puede ser
        el fin: la Salida está en la misma sección (p. ej. la aguja) que la
        Entrada o Retroceso que protege el primer CV del bloqueo.
        """
        sig = señales[inicio]
        origen = referencia_id(sig.get("Sección"), dependencia_id)
        direccion = sig.get("Lado")
        if origen is None or direccion not in ("Par", "Impar"):
            return []
        cola = deque([(origen, direccion, [])])
        visitados = set()
        encontrados = []
        while cola:
            actual, dir_actual, camino = cola.popleft()
            previa = camino[-1] if camino else None
            estado = (actual, dir_actual, previa)
            if estado in visitados:
                continue
            visitados.add(estado)
            nuevo_camino = camino + [actual]
            dep_act, id_act = actual.split(":", 1)
            if actual != origen and camino:
                señales_salida = [
                    s for sid, s in señales.items()
                    if sid != inicio and s.get("Tipo") == "Salida" and sid not in liberacion
                    and referencia_id(s.get("Sección"), dependencia_id) == actual
                    and s.get("Lado") == dir_actual
                    and any(
                        vecino == previa and pin == s.get("Pin", 0)
                        for vecino, pin in conexiones_seccion(
                            dependencias[dep_act]["Secciones"][id_act],
                            "Par" if dir_actual == "Impar" else "Impar", dep_act
                        )
                    )
                ]
                if señales_salida:
                    continue
            if (actual in secciones_objetivo and (admite_origen or actual != origen)
                    and dir_actual == lado_bloqueo):
                encontrados.append((actual, dir_actual, nuevo_camino))
                continue
            seccion = dependencias[dep_act].get("Secciones", {}).get(id_act, {})
            for siguiente, pin in salidas_desde(seccion, dir_actual, dep_act, previa, sig.get("Pin", 0)):
                if siguiente in nuevo_camino:
                    continue
                dep_sig, id_sig = siguiente.split(":", 1)
                if dep_sig not in dependencias or id_sig not in dependencias[dep_sig].get("Secciones", {}):
                    continue
                refs = connections_by_side(seccion, dep_act)[dir_actual]
                ref = refs[pin] if pin < len(refs) else None
                invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
                siguiente_dir = ("Par" if dir_actual == "Impar" else "Impar") if invierte else dir_actual
                cola.append((siguiente, siguiente_dir, nuevo_camino))
        return encontrados

    def camino_pasa_retroceso(inicio, camino):
        """Indica si el trayecto atraviesa una Retroceso orientada hacia él."""
        if len(camino) < 2:
            return False
        direccion = señales[inicio].get("Lado")
        if direccion not in ("Par", "Impar"):
            return False
        for previa, actual in zip(camino, camino[1:]):
            dep_prev, id_prev = previa.split(":", 1)
            dep_act, id_act = actual.split(":", 1)
            seccion_prev = dependencias.get(dep_prev, {}).get("Secciones", {}).get(id_prev, {})
            conexiones = conexiones_seccion(seccion_prev, direccion, dep_prev)
            pin_salida = next((pin for vecino, pin in conexiones if vecino == actual), None)
            if pin_salida is None:
                return False
            refs = connections_by_side(seccion_prev, dep_prev)[direccion]
            ref = refs[pin_salida] if pin_salida < len(refs) else None
            invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
            siguiente_direccion = ("Par" if direccion == "Impar" else "Impar") if invierte else direccion
            entradas = conexiones_seccion(
                dependencias.get(dep_act, {}).get("Secciones", {}).get(id_act, {}),
                "Par" if siguiente_direccion == "Impar" else "Impar",
                dep_act,
            )
            if any(
                s.get("Tipo") == "Retroceso"
                and referencia_id(s.get("Sección"), dependencia_id) == actual
                and s.get("Lado") == siguiente_direccion
                and any(vecino == previa and pin == s.get("Pin", 0) for vecino, pin in entradas)
                for s in señales.values()
            ):
                return True
            direccion = siguiente_direccion
        return False

    def señal_liberacion(fin, direccion, siguiente=None):
        """Señal situada en la sección siguiente a fin, en el pin que la une con fin.

        Se buscan las señales de la sección siguiente orientadas en el sentido
        de la ruta cuyo Pin es el que conecta con fin. Si se indica siguiente
        (y es vecina de fin en ese sentido), solo se considera esa sección;
        útil cuando fin es una aguja con varias salidas.
        """
        dep_fin, id_fin = fin.split(":", 1)
        seccion = dependencias.get(dep_fin, {}).get("Secciones", {}).get(id_fin, {})
        salidas = conexiones_seccion(seccion, direccion, dep_fin)
        if any(vecino == siguiente for vecino, _ in salidas):
            salidas = [(v, p) for v, p in salidas if v == siguiente]
        refs = connections_by_side(seccion, dep_fin)[direccion]
        candidatas = []
        for vecino, pin_salida in salidas:
            ref = refs[pin_salida] if pin_salida < len(refs) else None
            invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
            dir_sig = ("Par" if direccion == "Impar" else "Impar") if invierte else direccion
            dep_sig, id_sig = vecino.split(":", 1)
            dep_datos = dependencias.get(dep_sig, {})
            entradas = conexiones_seccion(
                dep_datos.get("Secciones", {}).get(id_sig, {}),
                "Par" if dir_sig == "Impar" else "Impar",
                dep_sig,
            )
            pines = {pin for v, pin in entradas if v == fin}
            # Las de la dependencia de la sección, y las de esta dependencia
            # sobre una sección de la vecina (salida en el límite).
            fuentes = [(dep_sig, dep_datos.get("Señales", {}))]
            if dep_sig != dependencia_id:
                fuentes.append((dependencia_id, señales))
            for dep_señal, señales_dep in fuentes:
                for sid, sig in señales_dep.items():
                    if (
                        not sig.get("ERTMS")
                        and referencia_id(sig.get("Sección"), dep_señal) == vecino
                        and sig.get("Lado") == dir_sig
                        and sig.get("Pin", 0) in pines
                    ):
                        candidatas.append(sid if dep_señal == dependencia_id else f"{dep_señal}:{sid}")
        if len(candidatas) > 1:
            print(
                f"Aviso: varias señales protegen la sección siguiente a {nombre_seccion(fin)}: "
                f"{', '.join(candidatas)}; se usa {candidatas[0]} como SeñalLiberación",
                file=sys.stderr,
            )
        return candidatas[0] if candidatas else None

    def caminos_paso(inicio, objetivos):
        """Todos los caminos desde la señal de inicio hasta las secciones de
        objetivos (sección → sentido requerido), atravesando Salidas.

        Cada camino termina en la primera sección objetivo alcanzada en su
        sentido; la propia sección de la señal también puede serlo. Solo se
        sale de la dependencia para alcanzar directamente un objetivo.
        Devuelve tuplas (sección, sentido, camino).
        """
        sig = señales[inicio]
        origen = referencia_id(sig.get("Sección"), dependencia_id)
        direccion = sig.get("Lado")
        if origen is None or direccion not in ("Par", "Impar"):
            return []
        encontrados = []
        pila = [(origen, direccion, [])]
        while pila:
            actual, dir_actual, camino = pila.pop()
            nuevo_camino = camino + [actual]
            if objetivos.get(actual) == dir_actual:
                encontrados.append((actual, dir_actual, nuevo_camino))
                continue
            dep_act, id_act = actual.split(":", 1)
            if dep_act != dependencia_id:
                continue
            seccion = dependencias[dep_act]["Secciones"][id_act]
            refs = connections_by_side(seccion, dep_act)[dir_actual]
            for siguiente, pin in reversed(salidas_desde(seccion, dir_actual, dep_act, camino[-1] if camino else None,
                                                          sig.get("Pin", 0))):
                if siguiente in nuevo_camino:
                    continue
                dep_sig, id_sig = siguiente.split(":", 1)
                if id_sig not in dependencias.get(dep_sig, {}).get("Secciones", {}):
                    continue
                if dep_sig != dependencia_id and siguiente not in objetivos:
                    continue
                ref = refs[pin] if pin < len(refs) else None
                invierte = ref.get("InvertirParidad", False) if isinstance(ref, dict) else False
                dir_sig = ("Par" if dir_actual == "Impar" else "Impar") if invierte else dir_actual
                pila.append((siguiente, dir_sig, nuevo_camino))
        return encontrados

    def agregar(inicio, destino, fin, tipo, bloqueo=None, camino=None, liberacion=None, alternativo=None):
        clave = (inicio, tipo, destino, fin, alternativo)
        if clave in vistos:
            return
        try:
            posiciones = construir_ruta(
                dependencia_id, dependencia, inicio, fin, dependencias,
                camino_esperado=camino,
            )
        except ValueError:
            return
        ruta = {"Inicio": inicio, "Tipo": tipo, "Destino": destino, "SecciónFin": fin}
        if alternativo is not None:
            ruta["Alternativo"] = alternativo
        if posiciones:
            ruta["PosiciónAparatos"] = posiciones
        if bloqueo:
            ruta["Bloqueo"] = bloqueo
        if liberacion:
            ruta["SeñalLiberación"] = liberacion
        if obtener_seccion(fin).get("Estacionamiento"):
            ruta["DiferímetroDeslizamiento"] = {}
        resultado.append(ruta)
        caminos_ruta.append(camino)
        vistos.add(clave)

    def agregar_alternativos(inicio, destino, tipo, opciones, bloqueo=None):
        """Añade las opciones (fin, camino, liberación) con el mínimo número
        de agujas a desviada. Si quedan varias, la segunda y siguientes son
        alternativas: con dos, Alternativo 0; con más, 1, 2, ...

        A igual número de desviadas se prefiere el camino más corto y, a
        igual longitud, el que sigue antes por directa.
        """
        evaluadas, vistos_caminos = [], set()
        for fin, camino, liberacion in opciones:
            if tuple(camino) in vistos_caminos:
                continue
            vistos_caminos.add(tuple(camino))
            try:
                posiciones = construir_ruta(
                    dependencia_id, dependencia, inicio, fin, dependencias,
                    camino_esperado=camino,
                )
            except ValueError:
                continue
            desviadas = sum(1 for pines in posiciones.values() if pines != [0, 0])
            pines = tuple(
                tuple(posiciones[ref]) for ref in map(nombre_seccion, camino) if ref in posiciones
            )
            evaluadas.append(((desviadas, len(camino), pines), fin, camino, liberacion))
        if not evaluadas:
            return
        evaluadas.sort(key=lambda opcion: opcion[0])
        minimas = [opcion for opcion in evaluadas if opcion[0][0] == evaluadas[0][0][0]]
        for indice, (_, fin, camino, liberacion) in enumerate(minimas):
            if indice == 0:
                alternativo = None
            elif len(minimas) == 2:
                alternativo = 0
            else:
                alternativo = indice
            agregar(inicio, destino, fin, tipo, bloqueo, camino,
                    liberacion=liberacion, alternativo=alternativo)

    def datos_bloqueo(bloqueo):
        """Destino, CVs[0], sección y sentido de fin del itinerario hacia el
        bloqueo, y la señal que protege CVs[0]; None si no puede generarse."""
        bloq_id = bloqueo.get("Colateral")
        if not bloq_id:
            return None
        bloqueo_id = bloq_id + bloqueo.get("Vía", "")
        if bloqueo_id not in destinos_cfg:
            print(
                f"Aviso: el Bloqueo {bloqueo_id} no tiene entrada en DestinosRuta; se omiten sus rutas",
                file=sys.stderr,
            )
            return None
        cvs = [referencia_id(c, dependencia_id) for c in bloqueo.get("CVs", [])]
        # bloqueo::bloqueo asocia señal_entrada usando CVs[0] y Lado.
        # El itinerario termina en la sección donde está esa señal.
        cv_entrada = cvs[0] if cvs else None
        # Sin Entrada (p. ej. una contravía protegida solo por una señal de
        # retroceso), el itinerario termina en la Retroceso que protege CVs[0].
        señales_entrada = [
            (sid, s) for tipo in ("Entrada", "Retroceso") for sid, s in señales.items()
            if s.get("Tipo") == tipo and seccion_protegida(s) == cv_entrada
        ]
        if cv_entrada is None or not señales_entrada:
            print(
                f"Aviso: no se encuentra la Entrada (ni Retroceso) que protege el primer CV del Bloqueo {bloqueo_id}",
                file=sys.stderr,
            )
            return None
        señal_entrada, datos_señal = señales_entrada[0]
        seccion_entrada = referencia_id(datos_señal.get("Sección"), dependencia_id)
        if seccion_entrada is None:
            return None
        # Itinerario: termina en la Sección de la Entrada asociada al bloqueo.
        # Si la paridad cambia entre el trayecto y la estación (conexión con
        # InvertirParidad), la Sección de la Entrada se recorre en el sentido
        # opuesto al Lado del bloqueo.
        lado_entrada = bloqueo.get("Lado")
        if lado_entrada in ("Par", "Impar"):
            dep_cv = cv_entrada.split(":", 1)[0]
            hacia_estacion = "Par" if lado_entrada == "Impar" else "Impar"
            if any(ref and ref.get("InvertirParidad", False) and ref.get("Id") == seccion_entrada
                   for ref in connections_by_side(obtener_seccion(cv_entrada), dep_cv)[hacia_estacion]):
                lado_entrada = hacia_estacion
        return {
            "id": bloqueo_id,
            "cv_entrada": cv_entrada,
            "seccion_entrada": seccion_entrada,
            "lado_entrada": lado_entrada,
            "señal_entrada": señal_entrada,
            # Los BAD/BLAD solo admiten salidas en el sentido preferente.
            "admite_salida": not (bloqueo.get("Tipo") in ("BAD", "BLAD")
                                  and bloqueo.get("Lado") != bloqueo.get("SentidoPreferente")),
        }

    bloqueos = [
        (bloqueo, datos) for bloqueo in dependencia.get("Bloqueos", [])
        if (datos := datos_bloqueo(bloqueo)) is not None
    ]
    # Entradas que protegen el primer CV de un bloqueo: sus itinerarios hacia
    # bloqueos se generan como pasos.
    entradas_exteriores = list(dict.fromkeys(
        datos["señal_entrada"] for _, datos in bloqueos
        if señales[datos["señal_entrada"]].get("Tipo") == "Entrada"
    ))
    retrocesos_protegidos = {
        protegida for s in señales.values()
        if s.get("Tipo") == "Retroceso"
        and (protegida := seccion_protegida(s)) is not None
    }

    # Las Retroceso y Maniobra inician maniobras hasta la señal siguiente;
    # sin Retroceso, también las Entradas.
    retrocesos = [sid for sid, s in señales.items() if s.get("Tipo") == "Retroceso"]
    fuentes_maniobra = (retrocesos or [sid for sid, s in señales.items() if s.get("Tipo") == "Entrada"]) + [
        sid for sid, s in señales.items() if s.get("Tipo") == "Maniobra"
    ]
    destinos_maniobra = {"Entrada", "Retroceso", "Maniobra", "Salida", "Topera"}
    for inicio, señal in señales.items():
        if inicio in liberacion:
            continue
        tipo_inicio = señal.get("Tipo")
        alcanzables_itinerario = recorrido(inicio, {"Entrada", "Salida", "Topera"})
        alcanzables_maniobra = recorrido(inicio, destinos_maniobra)
        # Entre una señal de inicio y un destino se agrupan todos los caminos
        # posibles, y se quedan los de mínimo número de agujas a desviada.
        opciones = {"Itinerario": defaultdict(list), "Maniobra": defaultdict(list)}
        if tipo_inicio in ("Entrada", "Salida"):
            for sid, seccion, camino in alcanzables_itinerario:
                if señales[sid].get("Tipo") in ("Entrada", "Salida", "Topera") and sid in destinos_cfg and sid not in liberacion:
                    if len(camino) > 1:
                        opcion = (nombre_seccion(camino[-2]), camino[:-1], None)
                        opciones["Itinerario"][sid].append(opcion)
                        if tipo_inicio == "Entrada" and not camino_pasa_retroceso(inicio, camino):
                            opciones["Maniobra"][sid].append(opcion)
        if inicio in fuentes_maniobra:
            for sid, seccion, camino in alcanzables_maniobra:
                if señales[sid].get("Tipo") in destinos_maniobra and sid in destinos_cfg and sid not in liberacion:
                    if len(camino) > 1:
                        opciones["Maniobra"][sid].append((nombre_seccion(camino[-2]), camino[:-1], None))
        for tipo, por_destino in opciones.items():
            for sid, lista in por_destino.items():
                agregar_alternativos(inicio, sid, tipo, lista)

        # Una Entrada también inicia rutas hacia un bloqueo cuando no hay
        # ninguna Salida entre ella y el bloqueo (p. ej. una bifurcación):
        # recorrido_bloqueo no atraviesa Salidas, así que en una estación
        # normal el camino desde la Entrada se corta en su Salida.
        # Una Maniobra también sale a un bloqueo, solo en maniobra, cuando una
        # Entrada o Retroceso en sentido contrario protege la estación de él.
        if tipo_inicio not in ("Salida", "Entrada", "Maniobra"):
            continue
        for bloqueo, datos in bloqueos:
            if not datos["admite_salida"]:
                continue
            bloqueo_id = datos["id"]
            cv_entrada = datos["cv_entrada"]
            seccion_entrada = datos["seccion_entrada"]
            lado_entrada = datos["lado_entrada"]
            for sec, dir_fin, camino in (recorrido_bloqueo(inicio, {seccion_entrada}, lado_entrada, admite_origen=True)
                                         if tipo_inicio != "Maniobra"
                                         and inicio not in entradas_exteriores else []):
                agregar(
                    inicio, bloqueo_id, nombre_seccion(sec), "Itinerario", bloqueo_id, camino,
                    liberacion=señal_liberacion(sec, dir_fin, cv_entrada),
                )

            # Maniobra: conserva el límite en CVs[0] (seccionprev de Entrada),
            # salvo que haya un Retroceso previo alcanzable en ese trayecto.
            for sec, _, camino in recorrido_bloqueo(inicio, {cv_entrada}, bloqueo.get("Lado")):
                idx_retroceso = next(
                    (i for i, ref in enumerate(camino) if ref in retrocesos_protegidos and i > 0),
                    None,
                )
                camino_maniobra = camino[:idx_retroceso + 1] if idx_retroceso is not None else camino
                agregar(
                    inicio, bloqueo_id, nombre_seccion(camino_maniobra[-1]),
                    "Maniobra", bloqueo_id, camino_maniobra,
                )

    # Pasos: desde cada Entrada exterior hasta cada bloqueo alcanzable, con
    # el mínimo número de agujas a desviada (0: paso directo). Si hay varios
    # caminos con ese mínimo, el segundo y siguientes son alternativos.
    objetivos = {
        datos["seccion_entrada"]: datos["lado_entrada"]
        for _, datos in bloqueos if datos["admite_salida"]
    }
    for inicio in entradas_exteriores:
        candidatos = defaultdict(list)
        for sec, dir_fin, camino in caminos_paso(inicio, objetivos):
            for _, datos in bloqueos:
                if (datos["admite_salida"] and datos["seccion_entrada"] == sec
                        and datos["lado_entrada"] == dir_fin):
                    candidatos[datos["id"]].append((
                        nombre_seccion(sec), camino,
                        señal_liberacion(sec, dir_fin, datos["cv_entrada"]),
                    ))
        for bloqueo_id, opciones_bloqueo in candidatos.items():
            agregar_alternativos(inicio, bloqueo_id, "Itinerario", opciones_bloqueo, bloqueo=bloqueo_id)

    # Los itinerarios a estacionamiento reciben su rebase equivalente.
    # Siguen el mismo camino y conservan su Alternativo.
    for ruta, camino in list(zip(resultado, caminos_ruta)):
        if ruta["Tipo"] == "Itinerario" and obtener_seccion(ruta["SecciónFin"]).get("Estacionamiento"):
            agregar(ruta["Inicio"], ruta["Destino"], ruta["SecciónFin"], "Rebase",
                    camino=camino, alternativo=ruta.get("Alternativo"))
    return resultado


def avisar_reglas(dependencia):
    """Emite advertencias de coherencia en rutas ya configuradas."""
    señales = dependencia.get("Señales", {})
    secciones = dependencia.get("Secciones", {})
    bloqueos = {b.get("Colateral", "") + b.get("Vía", "") for b in dependencia.get("Bloqueos", [])}
    for ruta in dependencia.get("Rutas", []):
        fin = ruta.get("SecciónFin")
        fin_local = fin.split(":", 1)[-1] if isinstance(fin, str) else fin
        if secciones.get(fin_local, {}).get("Estacionamiento") and ruta.get("Tipo") in ("Maniobra", "Rebase") and "DiferímetroDeslizamiento" not in ruta:
            print(f"Aviso: ruta {ruta.get('Inicio')}→{ruta.get('Destino')} termina en Estacionamiento sin DiferímetroDeslizamiento", file=sys.stderr)
        if señales.get(ruta.get("Inicio"), {}).get("Tipo") == "Salida" and ruta.get("Tipo") in ("Itinerario", "Maniobra") and ruta.get("Destino") not in bloqueos:
            print(f"Aviso: ruta de salida {ruta.get('Inicio')} ({ruta.get('Tipo')}) no termina en un Bloqueo", file=sys.stderr)


def generar_manual(dep="TMB"):
    """Reproduce las rutas manuales históricas; ENCE_FCD usa dep="TMB"."""
    rutas = []
    raiz = Path(__file__).resolve().parents[2]
    if dep == "VG":
        config = json.loads((raiz / "dist/villalba.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="VG")
        generar = partial(generar, dependencias=config["Dependencias"])

        # tipo señales_inicio destinos
        # I,R E1,E3 S1/1,CV1;S1/2,CV2;S1/3,CV3;S1/4,CV4;S1/5,CV5
        rutas += generar(dependencia_id, dependencia, inicios=["E1", "E3"], destinos=[(f"S1/{i}", f"CV{i}") for i in range(1,6)]+[("FV6", "CV6")], tipos=["Itinerario", "Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E1", "E3"], destinos=[("S1/7-11", "A19")], tipos=["Rebase"])
        rutas += generar(dependencia_id, dependencia, inicios=["R3"], destinos=[(f"S1/{i}", f"CV{i}") for i in range(1,6)]+[("FV6", "CV6")], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["R3"], destinos=[("S1/7-11", "A19")], tipos=["Maniobra"])

        rutas += generar(dependencia_id, dependencia, inicios=["E2", "E4", "E6"], destinos=[(f"S2/{i}", f"CV{i}") for i in [1,2,3,4,5]], tipos=["Itinerario", "Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["R4"], destinos=[(f"S2/{i}", f"CV{i}") for i in [1,2,3,4,5]], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["R2"], destinos=[(f"S2/{i}", f"CV{i}") for i in [1,3,5]], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E2", "E4", "E6"], destinos=[("S2/7-9", "A22")], tipos=["Rebase"])
        rutas += generar(dependencia_id, dependencia, inicios=["E2", "R2", "R4"], destinos=[("S2/7-9", "A22")], tipos=["Maniobra"])

        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in [1,2,3,4,5]]+["S1/7-11"], destinos=[("ES1", "A2"), ("ES2", "CVE2"), ("CR", "CVE4")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in range(1,7)]+["S2/7-9"], destinos=[("TR1", "CVE1"),("TR2","CVE3")], tipos=["Itinerario"])

        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in [1,3,5]]+["S1/7-11"], destinos=[("ES1", "A2")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in [1,2,3,4,5]]+["S1/7-11"], destinos=[("CR", "CVE4")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in range(1,7)]+["S2/7-9"], destinos=[("TR2","CVE3")], tipos=["Maniobra"])
    elif dep == "CTL":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="CTL")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[(f"S1/{i}", f"CV{i}") for i in range(1,5)], tipos=["Itinerario", "Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["R1"], destinos=[(f"S1/{i}", f"CV{i}") for i in range(1,5)], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E2","E4"], destinos=[(f"S2/{i}", f"CV{i}") for i in range(1,5)], tipos=["Itinerario", "Rebase", "Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,5)], destinos=[("TOR:E1", "CVCTLTOR")], tipos=["Itinerario","Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,5)], destinos=[("CAR","A2")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,5)], destinos=[("CAR","CVCTLCAR")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in range(1,5)], destinos=[("TMB", "CVE1")], tipos=["Itinerario", "Maniobra"])
    elif dep == "ARB":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="ARB")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[(f"S1/{i}", f"CV{i}") for i in range(1,4)], tipos=["Itinerario", "Rebase", "Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("TMB:ARB", "TMB:A1")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("TMB:ARB", "TMB:CVPROXE1")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["E2","S2/4"], destinos=[(f"S2/{i}", f"CV{i}") for i in range(1,4)], tipos=["Itinerario", "Rebase", "Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,4)], destinos=[("TMB", "A2")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,4)], destinos=[("TMB", "CVPROXE2")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S1/{i}" for i in range(1,4)], destinos=[("FV4", "CV4")], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["S1/3"], destinos=[("FV5", "CV5")], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["M4"], destinos=[("S2/3", "CV3")], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["M2"], destinos=[("S2/4", "CV4")], tipos=["Maniobra"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in range(1,4)], destinos=[("CDM", "A1")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in range(1,4)], destinos=[("CDM", "CVCDMARB")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=[f"S2/{i}" for i in [1,3]], destinos=[("TMB:S1/1", "TMB:CV1")], tipos=["Itinerario","Maniobra","Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
    elif dep == "TMB":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="TMB")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("ARB:CDM", "ARB:A1")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("ARB:CDM", "ARB:CVCDMARB")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("S1/1", "CV1")], tipos=["Itinerario","Maniobra","Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1"], destinos=[("CTL", "A2")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1"], destinos=[("CTL", "CVTMBCTL")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2/2"], destinos=[("ARB", "A1")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2/2"], destinos=[("ARB", "CVPROXE1")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2/2"], destinos=[(f"ARB:S1/{i}", f"ARB:CV{i}") for i in [1,3]], tipos=["Itinerario","Maniobra","Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E2"], destinos=[("S2/2", "CV2")], tipos=["Itinerario"], params_ruta={"FAI": True,"TipoFAI": "Reserva", "DiferímetroDeslizamiento": {}})
    elif dep == "CDM":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="CDM")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1"], destinos=[("ARB", "A2")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1"], destinos=[("ARB", "ARB:CVCDMARB")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("S1/1", "CV1")], tipos=["Itinerario"], params_ruta={"FAI": True, "TipoFAI": "Reserva", "DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E2"], destinos=[("CAR2", "CV2")], tipos=["Itinerario"], params_ruta={"FAI": True, "TipoFAI": "Reserva", "DiferímetroDeslizamiento": {}})
    elif dep == "CAR":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="CAR")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1","S1/3"], destinos=[("CDM1", "A2")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["S1/1","S1/3"], destinos=[("CDM1", "CVCARCDM1")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2/2"], destinos=[("CTL", "A1")], tipos=["Itinerario"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2/2"], destinos=[("CTL", "CTL:CVCTLCAR")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("S1/3", "CV3")], tipos=["Itinerario"], params_ruta={"FAI": True, "TipoFAI": "Reserva", "DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E2"], destinos=[("S2/2", "CV2")], tipos=["Itinerario"], params_ruta={"FAI": True, "TipoFAI": "Reserva", "DiferímetroDeslizamiento": {}})
    elif dep == "TOR":
        config = json.loads((raiz / "dist/ENCE_FCD.json").read_text(encoding="utf-8"))
        dependencia_id, dependencia = load_dependencia(config, dependencia_id="TOR")
        generar = partial(generar, dependencias=config["Dependencias"])
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("CAR:S1/1", "CAR:CV1")], tipos=["Itinerario","Maniobra","Rebase"], params_ruta={"DiferímetroDeslizamiento": {}})
        rutas += generar(dependencia_id, dependencia, inicios=["E1"], destinos=[("FTOR", "A1")], tipos=["Maniobra"])
        rutas += generar(dependencia_id, dependencia, inicios=["S2"], destinos=[("CTL:E4", "CTL:CVCTLTOR")], tipos=["Itinerario"])

    return rutas

def load_dependencia(config, dependencia_id=None):
    if isinstance(config, (str, Path)):
        with Path(config).open(encoding="utf-8") as archivo:
            config = json.load(archivo)
    dependencias = config.get("Dependencias", {})
    if dependencia_id is None:
        if len(dependencias) != 1:
            raise ValueError("Indica dependencia_id cuando hay cero o varias dependencias")
        dependencia_id = next(iter(dependencias))
    if dependencia_id not in dependencias:
        raise ValueError(f"No existe la dependencia {dependencia_id!r}")
    return dependencia_id, dependencias[dependencia_id]


def main(config=None, inicios=None, destinos=None, tipos=None, dependencia_id=None, params_ruta=None, automatico=False, manual=None):
    """Genera rutas desde Python o desde la línea de comandos.

    Desde Python, config puede ser un dict ya cargado o una ruta; inicios
    y tipos son listas y destinos una lista de pares (id, sección_fin).
    Si se llama sin argumentos, se leen las opciones CLI como antes.
    """
    if all(valor is None for valor in (config, inicios, destinos, tipos, dependencia_id)):
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument("config", type=Path, nargs="?", help="JSON de configuración (no necesario con --manual)")
        parser.add_argument("--dependencia", help="id de dependencia (si hay varias)")
        parser.add_argument("--automatico", action="store_true", help="genera rutas a partir de señales y topología")
        parser.add_argument("--manual", nargs="?", const="TMB", choices=("VG", "CTL", "ARB", "TMB", "CDM", "CAR", "TOR"), help="emite las rutas manuales históricas (por defecto TMB/ENCE_FCD)")
        parser.add_argument("--inicios", help="ids separados por coma")
        parser.add_argument("--destinos", help="pares destino:sección_fin separados por coma")
        parser.add_argument("--tipos", help="tipos separados por coma")
        args = parser.parse_args()
        config = args.config
        dependencia_id = args.dependencia
        inicios = args.inicios
        destinos = args.destinos
        tipos = args.tipos
        automatico = args.automatico
        manual = args.manual

    try:
        if manual is not None:
            json.dump(generar_manual(manual), sys.stdout, ensure_ascii=False, indent=4)
            sys.stdout.write("\n")
            return 0
        if config is None:
            raise ValueError("Indica un JSON de configuración o usa --manual")
        if isinstance(config, (str, Path)):
            with Path(config).open(encoding="utf-8") as archivo:
                config = json.load(archivo)
        dependencia_id, dependencia = load_dependencia(config, dependencia_id)
        dependencias = config.get("Dependencias", {})
        avisar_reglas(dependencia)
        if automatico:
            rutas = generar_automaticas(dependencia_id, dependencia, dependencias)
            json.dump(rutas, sys.stdout, ensure_ascii=False, indent=4)
            sys.stdout.write("\n")
            return 0
        if isinstance(inicios, str):
            inicios = parsear_lista(inicios, "inicios")
        if isinstance(destinos, str):
            destinos = parsear_destinos(destinos)
        if isinstance(tipos, str):
            tipos = parsear_lista(tipos, "tipos")
        if not inicios or not destinos or not tipos:
            raise ValueError("inicios, destinos y tipos no pueden estar vacíos")
        destinos = [(destino, fin) for destino, fin in destinos]
        tipos_validos = {"Itinerario", "Maniobra", "Rebase"}
        invalidos = [tipo for tipo in tipos if tipo not in tipos_validos]
        if invalidos:
            raise ValueError(f"Tipos de itinerario no válidos: {', '.join(invalidos)}")
        rutas = generar(dependencia_id, dependencia, inicios, destinos, tipos, params_ruta, dependencias)
        json.dump(rutas, sys.stdout, ensure_ascii=False, indent=4)
        sys.stdout.write("\n")
        return 0
    except (OSError, json.JSONDecodeError, ValueError, KeyError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
