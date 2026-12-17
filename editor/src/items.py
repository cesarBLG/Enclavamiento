"""Modelo geométrico de los elementos de vía.

Las posiciones y los puntos se expresan en las mismas unidades continuas. Los
puntos guardados en cada sección son locales respecto a su posición.
"""

from enum import Enum
import json
import math
from pathlib import Path
from typing import Dict, List, Tuple

GEOMETRY_TOLERANCE = 1e-5

class TipoElemento(Enum):
    CV_LINEAL = 1
    AGUJA = 2
    CRUZAMIENTO = 3
    TOPERA = 4
    SEÑAL = 5
    BLOQUEO = 6
    DEPENDENCIA = 7
    IGA = 8

class Lado(Enum):
    Par = 0
    Impar = 1

    def opp_lado(self):
        return Lado.Par if self == Lado.Impar else Lado.Impar


class Direccion(Enum):
    E = 0
    SE = 1
    S = 2
    SW = 3
    W = 4
    NW = 5
    N = 6
    NE = 7

class Point:
    __slots__ = ("x", "y")

    def __init__(self, x=0.0, y=0.0):
        self.x, self.y = float(x), float(y)

    def __add__(self, other):
        return Point(self.x + other.x, self.y + other.y)

    def __sub__(self, other):
        return Point(self.x - other.x, self.y - other.y)

    def __mul__(self, scalar):
        return Point(self.x * scalar, self.y * scalar)

    __rmul__ = __mul__

    def __truediv__(self, scalar):
        return Point(self.x / scalar, self.y / scalar)

    def __iter__(self):
        yield self.x
        yield self.y

    def __getitem__(self, index):
        return (self.x, self.y)[index]

    def __hash__(self):
        return hash((self.x, self.y))

    def __eq__(self, other):
        return isinstance(other, Point) and self.close_to(other)

    def close_to(self, other: "Point", tol=GEOMETRY_TOLERANCE):
        return abs(self.x - other.x) <= tol and abs(self.y - other.y) <= tol

    def serialize(self):
        return [self.x, self.y]

    def get_rotated(self, angle):
        if isinstance(angle, Angle):
            angle = angle.angle
        c, s = math.cos(angle), math.sin(angle)
        return Point(self.x * c - self.y * s, self.x * s + self.y * c)

    @classmethod
    def deserialize(cls, data):
        if not isinstance(data, (list, tuple)) or len(data) != 2:
            raise ValueError("Un punto debe contener dos coordenadas.")
        if any(not isinstance(value, (int, float)) or not math.isfinite(value) for value in data):
            raise ValueError("Las coordenadas deben ser números finitos.")
        return cls(*data)


class Angle:
    __slots__ = ("angle",)

    def __init__(self, angle=0.0):
        self.angle = float(angle) % (2 * math.pi)

    def __add__(self, other):
        return Angle(self.angle + (other.angle if isinstance(other, Angle) else other))

    def __radd__(self, other):
        return self + other

    def __sub__(self, other):
        return Angle(self.angle - (other.angle if isinstance(other, Angle) else other))

    def __mul__(self, scalar):
        return Angle(self.angle * scalar)

    __rmul__ = __mul__

    def __float__(self):
        return self.angle

    def opposite(self) -> Angle:
        return Angle(self.angle+math.pi)

    def close_to(self, other: "Angle", tol=GEOMETRY_TOLERANCE):
        diff = abs(self.angle - other.angle) % (2 * math.pi)
        return min(diff, 2 * math.pi - diff) <= tol

    def serialize(self):
        return self.angle


def get_angle(point1: Point, point2: Point) -> Angle:
    return Angle(math.atan2(point2.y - point1.y, point2.x - point1.x))


class TipoSeñal(Enum):
    Entrada = 0
    Salida = 1
    Avanzada = 2
    Intermedia = 3
    Maniobra = 4
    Retroceso = 5


class IdElemento:
    def __init__(self, id: str, dep: str = None, canonical: bool = False):
        if canonical:
            if dep is None:
                raise ValueError(f"Dependencia desconocida para {id}")
            self.id, self.dep, self.id_corto = id, dep, id
            return
        idx = id.find(":")
        if idx != -1:
            self.id, self.dep, self.id_corto = id, id[:idx], id[idx + 1:]
        elif dep is not None:
            self.id, self.dep, self.id_corto = dep + ":" + id, dep, id
        else:
            raise ValueError(f"Dependencia desconocida para {id}")

    def __eq__(self, other):
        return isinstance(other, IdElemento) and self.id == other.id

    def __hash__(self):
        return hash(self.id)

class Item:
    def __init__(self, id: IdElemento, tipo: TipoElemento, position: Point,
                 rotation: Angle = None):
        self.id = id
        self.tipo = tipo
        self.posicion = position if isinstance(position, Point) else Point(*position)
        self.rotacion = rotation if isinstance(rotation, Angle) else Angle(rotation or 0)
        self._svg_components_key = None
        self._svg_components_cache = None
        self._canvas_svg_pixmaps = {}

    def _visual_state(self):
        def freeze(value):
            if isinstance(value, Point):
                return (value.x, value.y)
            if isinstance(value, Angle):
                return value.angle
            if isinstance(value, Enum):
                return value.value
            if isinstance(value, (tuple, list)):
                return tuple(freeze(part) for part in value)
            if isinstance(value, dict):
                return tuple(sorted((key, freeze(part)) for key, part in value.items()))
            return value
        return tuple(sorted((name, freeze(value)) for name, value in vars(self).items()
                            if name not in {"posicion", "_svg_components_key",
                                            "_svg_components_cache", "_canvas_svg_pixmaps"}))

    def generate_svg_components(self, related_items=()):
        related_key = None
        if isinstance(self, Bloqueo):
            connected_cv = next((other for other in related_items
                                 if isinstance(other, CvLineal)
                                 and other.matches(self.position, self.rotation + Angle(math.pi))), None)
            if connected_cv is not None:
                connected_port = next(
                    index for index, (position, angle) in enumerate(connected_cv.get_outs())
                    if position.close_to(self.position)
                    and angle.close_to(self.rotation + Angle(math.pi))
                )
                close_position, close_angle = connected_cv.get_outs()[connected_port]
                neighbors = tuple(sorted(
                    (id(other), other.position.x, other.position.y, other._visual_state())
                    for other in related_items
                    if isinstance(other, SeccionVia) and other is not connected_cv
                    and any(position.close_to(close_position)
                            and angle.close_to(close_angle + Angle(math.pi))
                            for position, angle in other.get_outs())
                ))
                related_key = (
                    (id(connected_cv), connected_cv.position.x,
                     connected_cv.position.y, connected_cv._visual_state()),
                    neighbors,
                )
        key = (self._visual_state(), related_key)
        if key != self._svg_components_key:
            from svg.svg_export import generate_item_svg_components
            self._svg_components_cache = generate_item_svg_components(self, related_items)
            self._svg_components_key = key
            self._canvas_svg_pixmaps = {}
        return self._svg_components_cache

    @property
    def position(self):
        return self.posicion

    @position.setter
    def position(self, value):
        self.posicion = value if isinstance(value, Point) else Point(*value)

    @property
    def rotation(self):
        return self.rotacion

    @rotation.setter
    def rotation(self, value):
        self.rotacion = value if isinstance(value, Angle) else Angle(value)

    def rotate(self, amount):
        # amount se expresa en radianes en el nuevo modelo.
        delta = amount if isinstance(amount, Angle) else Angle(
            amount * math.pi / 4 if isinstance(amount, int) else amount
        )
        self.rotacion = self.rotacion + delta

    def serialize(self):
        return {"id": self.id.id, "posicion": self.position.serialize(),
                "rotacion": self.rotation.serialize()}

    @staticmethod
    def deserialize(data, dependency):
        if not isinstance(data, dict):
            raise ValueError("Cada elemento debe ser un objeto JSON.")
        constructors = {"CvLineal": CvLineal.deserialize,
                        "Aguja": Aguja.deserialize,
                        "Cruzamiento": Cruzamiento.deserialize,
                        "Señal": Señal.deserialize,
                        "Topera": Topera.deserialize,
                        "Bloqueo": Bloqueo.deserialize,
                        "Dependencia": Dependencia.deserialize,
                        "IGA": IGA.deserialize}
        kind = data.get("tipo")
        if kind not in constructors:
            raise ValueError(f"Tipo de elemento desconocido: {kind!r}.")
        return constructors[kind](data, dependency)

    @staticmethod
    def _base(data, dependency):
        if not isinstance(data.get("id"), str):
            raise ValueError("Falta el identificador del elemento.")
        ident = IdElemento(data["id"], dependency)
        position = Point.deserialize(data.get("posicion"))
        rotation = data.get("rotacion", 0.0)
        if not isinstance(rotation, (int, float)) or not math.isfinite(rotation):
            raise ValueError(f"Rotación inválida para {ident.id}.")
        return ident, position, Angle(rotation)


class SeccionVia(Item):
    def matches(self, pos: Point, direction: Angle) -> bool:
        return any(p.close_to(pos) and a.close_to(direction) for p, a in self.get_outs())

    def get_directions(self):
        # Compatibilidad temporal con utilidades antiguas; la geometría nueva y
        # el exportador trabajan con get_outs().
        return tuple(Direccion(round(angle.angle / (math.pi / 4)) % 8)
                     for _, angle in self.get_outs())


class CvLineal(SeccionVia):
    def __init__(self, id: IdElemento, position: Point,
                 points: List[Point] = None, rotation: Angle = None):
        super().__init__(id, TipoElemento.CV_LINEAL, position, rotation)
        if isinstance(points, int):  # firma anterior del editor: ángulo en octavos
            points = None
        self.points = [Point(0, 0)] + [p if isinstance(p, Point) else Point(*p)
                                      for p in (points or [Point(30, 0)])]
        self.lado = None
        self.tipo_cv = None
        self.offset = self.length() / 2
        # Side of the track its name stands on: "debajo" (default) or
        # "encima" (e.g. a double track's second track, signals below it).
        self.posicion_etiqueta = "debajo"

    def get_connections(self):
        return [(0, 1)]

    def get_oriented_connections(self, reverse):
        if reverse:
            return [1]
        else:
            return [0]

    def get_outs(self):
        points = [point.get_rotated(self.rotation) for point in self.points]
        return [
            (self.position + points[0], get_angle(points[1], points[0])),
            (self.position + points[-1], get_angle(points[-2], points[-1])),
        ]

    def get_cv(self):
        return self.id

    def length(self):
        total_length = 0.0
        for i in range(len(self.points) - 1):
            p1 = self.points[i]
            p2 = self.points[i + 1]
            segment_length = math.sqrt((p2.x - p1.x) ** 2 + (p2.y - p1.y) ** 2)
            total_length += segment_length
        return total_length

    def get_linear_position(self, distance: float) -> Point:
        if distance < 0:
            return self.points[0]
        remaining_distance = distance
        for i in range(len(self.points) - 1):
            p1 = self.points[i]
            p2 = self.points[i + 1]
            segment_length = math.sqrt((p2.x - p1.x) ** 2 + (p2.y - p1.y) ** 2)
            if remaining_distance <= segment_length:
                ratio = remaining_distance / segment_length
                x = p1.x + ratio * (p2.x - p1.x)
                y = p1.y + ratio * (p2.y - p1.y)
                return Point(x, y)
            remaining_distance -= segment_length
        return self.points[-1]

    def get_linear_angle(self, distance: float) -> Angle:
        if distance < 0:
            distance = 0
        remaining = distance
        for first, second in zip(self.points, self.points[1:]):
            length = math.hypot(second.x - first.x, second.y - first.y)
            if remaining <= length:
                return get_angle(first, second) + self.rotation
            remaining -= length
        return get_angle(self.points[-2], self.points[-1]) + self.rotation

    def serialize(self):
        return {**super().serialize(), "tipo": "CvLineal",
                "points": [p.serialize() for p in self.points[1:]],
                "lado": self.lado.name if self.lado else None,
                "tipo_cv": self.tipo_cv,
                "offset": self.offset,
                "posicion_etiqueta": self.posicion_etiqueta}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        item = cls(ident, position, [Point.deserialize(p) for p in data.get("points", [])], rotation)
        side = data.get("lado")
        if side is not None:
            try:
                item.lado = Lado[side]
            except (KeyError, TypeError):
                raise ValueError(f"Lado inválido para {ident.id}.") from None
        item.tipo_cv = data.get("tipo_cv")
        if item.tipo_cv not in (None, "Estacionamiento", "Trayecto"):
            raise ValueError(f"Tipo de CV inválido para {ident.id}.")
        item.posicion_etiqueta = data.get("posicion_etiqueta", "debajo")
        if item.posicion_etiqueta not in ("debajo", "encima"):
            raise ValueError(f"Posición de etiqueta inválida para {ident.id}.")
        # Older layouts stored the train's linear position under this key.
        item.offset = data.get("offset", data.get("distancia_tren", item.length() / 2))
        if not isinstance(item.offset, (int, float)) or not math.isfinite(item.offset) or not 0 <= item.offset <= item.length():
            raise ValueError(f"Offset inválido para {ident.id}.")
        return item


class Aguja(SeccionVia):
    def __init__(self, id: IdElemento, position: Point, rotation: Angle = None,
                 punta: List[Point] = None, normal: List[Point] = None,
                 invertida: List[Point] = None, angulo: float = None,
                 travesia: bool = False):
        super().__init__(id, TipoElemento.AGUJA, position, rotation)
        if angulo is None or not isinstance(angulo, (int, float)) or not math.isfinite(angulo):
            raise ValueError(f"Falta el ángulo de la aguja {id.id}.")
        self.angulo = float(angulo)
        self.points_punta = punta
        self.points_normal = normal
        self.points_invertida = invertida
        self.is_travesia = bool(travesia)
        self.lado = None
        self.cv = None

    def get_connections(self):
        return [(0, 2), (1, 2)]

    def get_oriented_connections(self, reverse):
        if reverse:
            return [2]
        else:
            return [0,1]

    def get_outs(self):
        outs = []
        for index, path in enumerate((self.points_normal, self.points_invertida, self.points_punta)):
            if index == 2 and self.is_travesia:
                outs.append((self.position, self.rotation))
                continue
            points = [point.get_rotated(self.rotation) for point in path]
            outs.append((self.position + points[-1],
                         get_angle(points[-2], points[-1])))
        return outs

    def get_cv(self):
        return self.cv

    def serialize(self):
        return {**super().serialize(), "tipo": "Aguja",
                "points_normal": [p.serialize() for p in self.points_normal],
                "points_invertida": [p.serialize() for p in self.points_invertida],
                "points_punta": [p.serialize() for p in self.points_punta],
                "angulo": self.angulo,
                "travesia": self.is_travesia,
                "cv": self.cv.id if self.cv else None,
                "lado": self.lado.name if self.lado else None}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        item = cls(ident, position, rotation,
                   [Point.deserialize(p) for p in data.get("points_punta", [])],
                   [Point.deserialize(p) for p in data.get("points_normal", [])],
                   [Point.deserialize(p) for p in data.get("points_invertida", [])],
                   data["angulo"] if "angulo" in data else None,
                   data.get("travesia", False))
        cv = data.get("cv")
        if cv:
            item.cv = IdElemento(cv, dependency)
        side = data.get("lado")
        if side is not None:
            try:
                item.lado = Lado[side]
            except (KeyError, TypeError):
                raise ValueError(f"Lado inválido para {ident.id}.") from None
        return item

class Cruzamiento(SeccionVia):
    def __init__(self, id: IdElemento, position: Point, rotation: Angle = None, tipo: int = 0,
                 p1: List[Point] = None, p2: List[Point] = None,
                 p3: List[Point] = None, p4: List[Point] = None, angulo: float = None):
        super().__init__(id, TipoElemento.CRUZAMIENTO, position, rotation)
        if angulo is None or not isinstance(angulo, (int, float)) or not math.isfinite(angulo):
            raise ValueError(f"Falta el ángulo del cruzamiento {id.id}.")
        self.angulo = float(angulo)
        self.points_p1 = p1
        self.points_p2 = p2
        self.points_p3 = p3
        self.points_p4 = p4
        self.tipo_cruzamiento = tipo
        self.lado = None
        self.cv = None

    def get_connections(self):
        if self.tipo_cruzamiento == 1:
            return [(0, 2), (1, 3), (0, 3), (1, 2)]
        else:
            return [(0, 2), (1, 3)]

    def get_oriented_connections(self, reverse):
        if reverse:
            return [2,3]
        else:
            return [0,1]

    def get_outs(self):
        outs = []
        for path in (self.points_p1, self.points_p2, self.points_p3, self.points_p4):
            points = [point.get_rotated(self.rotation) for point in path]
            outs.append((self.position + points[-1],
                         get_angle(points[-2], points[-1])))
        return outs

    def get_cv(self):
        return self.cv

    def serialize(self):
        return {**super().serialize(), "tipo": "Cruzamiento",
                "points_p1": [p.serialize() for p in self.points_p1],
                "points_p2": [p.serialize() for p in self.points_p2],
                "points_p3": [p.serialize() for p in self.points_p3],
                "points_p4": [p.serialize() for p in self.points_p4],
                "angulo": self.angulo,
                "tipo_cruzamiento": self.tipo_cruzamiento,
                "cv": self.cv.id if self.cv else None,
                "lado": self.lado.name if self.lado else None}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        item = cls(ident, position, rotation, data.get("tipo_cruzamiento", 0),
                   [Point.deserialize(p) for p in data.get("points_p1", [])],
                   [Point.deserialize(p) for p in data.get("points_p2", [])],
                   [Point.deserialize(p) for p in data.get("points_p3", [])],
                   [Point.deserialize(p) for p in data.get("points_p4", [])],
                   data["angulo"] if "angulo" in data else None)
        cv = data.get("cv")
        if cv:
            item.cv = IdElemento(cv, dependency)
        side = data.get("lado")
        if side is not None:
            try:
                item.lado = Lado[side]
            except (KeyError, TypeError):
                raise ValueError(f"Lado inválido para {ident.id}.") from None
        return item


class Señal(Item):
    def __init__(self, id: IdElemento, position: Point, tipo: TipoSeñal,
                 offset_pie: float = 6.0, rotation: Angle = None,
                 focos=None, aspectos_pantalla=None,
                 inicio_ruta: bool = True, final_ruta: bool = True,
                 posicion_etiqueta: str = "izquierda",
                 posicion_automatismos: str = "superior_izquierda",
                 aspecto_anterior_señal=None, itinerarios_desviada: bool = False,
                 inicio_proximidad=None, ertms: bool = False):
        super().__init__(id, TipoElemento.SEÑAL, position, rotation)
        self.tipo_señal = tipo
        self.offset_pie = float(offset_pie)
        self.focos = list(focos if focos is not None else ("V", "R", "B", "Az", "A"))
        self.aspectos_pantalla = list(aspectos_pantalla or [])
        self.inicio_ruta = inicio_ruta
        self.final_ruta = final_ruta
        self.posicion_etiqueta = posicion_etiqueta
        self.posicion_automatismos = posicion_automatismos
        self.aspecto_anterior_señal = dict(aspecto_anterior_señal or {})
        self.itinerarios_desviada = itinerarios_desviada
        self.inicio_proximidad = list(inicio_proximidad or [])
        # ERTMS virtual signal (marker board): drawn as a pantalla.
        self.ertms = ertms

    def get_outs(self):
        return [(self.position, self.rotation)]

    def serialize(self):
        return {**super().serialize(), "tipo": "Señal",
                "tipo_señal": self.tipo_señal.name,
                "offset_pie": self.offset_pie,
                "focos": self.focos,
                "aspectos_pantalla": self.aspectos_pantalla,
                "inicio_ruta": self.inicio_ruta,
                "final_ruta": self.final_ruta,
                "posicion_etiqueta": self.posicion_etiqueta,
                "posicion_automatismos": self.posicion_automatismos,
                "aspecto_anterior_señal": self.aspecto_anterior_señal,
                "itinerarios_desviada": self.itinerarios_desviada,
                "inicio_proximidad": self.inicio_proximidad,
                "ertms": self.ertms}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        try:
            signal_type = TipoSeñal[data["tipo_señal"]]
        except (KeyError, TypeError):
            raise ValueError(f"Tipo de señal inválido para {ident.id}.") from None
        offset = data.get("offset_pie", 6.0)
        if not isinstance(offset, (int, float)) or not math.isfinite(offset):
            raise ValueError(f"Desplazamiento del pie inválido para {ident.id}.")
        focos = data.get("focos", ["V", "R", "B", "Az", "A"])
        aspectos = data.get("aspectos_pantalla", [])
        inicio_ruta = data.get("inicio_ruta", True)
        final_ruta = data.get("final_ruta", True)
        posicion_etiqueta = data.get("posicion_etiqueta", "izquierda")
        posicion_automatismos = data.get("posicion_automatismos", "superior_izquierda")
        aspecto_anterior_señal = data.get("aspecto_anterior_señal", {})
        itinerarios_desviada = data.get("itinerarios_desviada", False)
        inicio_proximidad = data.get("inicio_proximidad", [])
        ertms = data.get("ertms", False)
        if posicion_automatismos in ("superior_derecha", "inferior_derecha"):
            posicion_automatismos = "derecha"
        if not isinstance(focos, list) or any(foco not in ("V", "R", "B", "Az", "A") for foco in focos):
            raise ValueError(f"Focos inválidos para {ident.id}.")
        if not isinstance(aspectos, list) or any(not isinstance(v, str) for v in aspectos):
            raise ValueError(f"Velocidades de pantalla inválidas para {ident.id}.")
        if not isinstance(inicio_ruta, bool) or not isinstance(final_ruta, bool):
            raise ValueError(f"Opciones de ruta inválidas para {ident.id}.")
        if not isinstance(aspecto_anterior_señal, dict) or any(
            not isinstance(k, str) or not isinstance(v, str)
            for k, v in aspecto_anterior_señal.items()
        ):
            raise ValueError(f"Aspecto anterior de señal inválido para {ident.id}.")
        if not isinstance(itinerarios_desviada, bool):
            raise ValueError(f"Itinerarios a desviada inválido para {ident.id}.")
        if not isinstance(ertms, bool):
            raise ValueError(f"ERTMS inválido para {ident.id}.")
        if not isinstance(inicio_proximidad, list) or any(not isinstance(v, str) for v in inicio_proximidad):
            raise ValueError(f"Inicio de proximidad inválido para {ident.id}.")
        if posicion_etiqueta not in ("izquierda", "derecha", "encima", "debajo"):
            raise ValueError(f"Posición de etiqueta inválida para {ident.id}.")
        annotation_positions = ("superior_izquierda", "inferior_izquierda", "derecha",
                                "superior", "inferior")
        if posicion_automatismos not in annotation_positions:
            raise ValueError(f"Posición de automatismos inválida para {ident.id}.")
        return cls(ident, position, signal_type, offset, rotation, focos, aspectos,
                   inicio_ruta, final_ruta, posicion_etiqueta, posicion_automatismos,
                   aspecto_anterior_señal, itinerarios_desviada, inicio_proximidad, ertms)

class Topera(Item):
    def __init__(self, id: IdElemento, position: Point, rotation: Angle = None):
        super().__init__(id, TipoElemento.TOPERA, position, rotation)

    def get_outs(self):
        return [(self.position, self.rotation)]

    def serialize(self):
        return {**super().serialize(), "tipo": "Topera"}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        return cls(ident, position, rotation)


class Bloqueo(Item):
    TIPOS = ("BAU", "BAD", "BAB", "BLAU", "BLAD", "BLAB")
    TIPOS_CON_SENTIDO = ("BAD", "BAB", "BLAD", "BLAB")

    def __init__(self, id: IdElemento, position: Point, rotation: Angle = None,
                 tipo_bloqueo: str = "BAU", sentido_preferente: str = "Emisor",
                 cvs_entrada: int = 1,
                 normalizacion_escape_automatica: bool = False,
                 deslizamiento_bloqueo: bool = True):
        super().__init__(id, TipoElemento.BLOQUEO, position, rotation)
        self.volteado = False
        self.tipo_bloqueo = tipo_bloqueo
        self.sentido_preferente = sentido_preferente
        self.cvs_entrada = cvs_entrada
        self.normalizacion_escape_automatica = normalizacion_escape_automatica
        self.deslizamiento_bloqueo = deslizamiento_bloqueo

    def display_side(self):
        """Return the local normal-side sign for the visual stack."""
        return 1 if self.volteado else -1

    def get_outs(self):
        return [(self.position, self.rotation)]

    def serialize(self):
        return {**super().serialize(), "tipo": "Bloqueo",
            "volteado": self.volteado,
            "tipo_bloqueo": self.tipo_bloqueo,
            "sentido_preferente": self.sentido_preferente,
            "cvs_entrada": self.cvs_entrada,
            "normalizacion_escape_automatica": self.normalizacion_escape_automatica,
            "deslizamiento_bloqueo": self.deslizamiento_bloqueo}

    @classmethod
    def deserialize(cls, data, dependency):
        ident, position, rotation = Item._base(data, dependency)
        tipo_bloqueo = data.get("tipo_bloqueo", "BAU")
        sentido_preferente = data.get("sentido_preferente", "Emisor")
        cvs_entrada = data.get("cvs_entrada", 1)
        normalizacion_escape_automatica = data.get("normalizacion_escape_automatica", False)
        deslizamiento_bloqueo = data.get("deslizamiento_bloqueo", True)
        if tipo_bloqueo not in cls.TIPOS:
            raise ValueError(f"Tipo de bloqueo inválido para {ident.id}.")
        if sentido_preferente not in ("Emisor", "Receptor"):
            raise ValueError(f"Sentido preferente inválido para {ident.id}.")
        if isinstance(cvs_entrada, bool) or not isinstance(cvs_entrada, int) or cvs_entrada not in (0, 1, 2):
            raise ValueError(f"Número de CVs de entrada inválido para {ident.id}.")
        if not isinstance(normalizacion_escape_automatica, bool) or not isinstance(deslizamiento_bloqueo, bool):
            raise ValueError(f"Opciones de bloqueo inválidas para {ident.id}.")
        item = cls(ident, position, rotation, tipo_bloqueo, sentido_preferente,
                   cvs_entrada, normalizacion_escape_automatica,
                   deslizamiento_bloqueo)
        volteado = data.get("volteado", False)
        if not isinstance(volteado, bool):
            raise ValueError(f"Orientación visual inválida para {ident.id}.")
        item.volteado = volteado
        return item


class Dependencia(Item):
    """Rótulo de estación asociado a la dependencia de trabajo."""
    def __init__(self, id: IdElemento, position: Point, nombre: str = "",
                 remoto: str = ""):
        super().__init__(id, TipoElemento.DEPENDENCIA, position)
        self.nombre = str(nombre)
        self.remoto = str(remoto)

    def serialize(self):
        return {**super().serialize(), "tipo": "Dependencia",
                "nombre": self.nombre, "remoto": self.remoto}

    @classmethod
    def deserialize(cls, data, dependency):
        if not isinstance(data.get("id"), str):
            raise ValueError("Falta el identificador del elemento.")
        station_id = data["id"]
        if station_id == f"{dependency}:{dependency}":
            station_id = dependency  # Normalize layouts saved by the earlier editor build.
        ident = IdElemento(station_id, dependency, canonical=True)
        position = Point.deserialize(data.get("posicion"))
        nombre, remoto = data.get("nombre", ""), data.get("remoto", "")
        if not isinstance(nombre, str) or not isinstance(remoto, str):
            raise ValueError(f"Datos de estación inválidos para {ident.id}.")
        return cls(ident, position, nombre, remoto)


class IGA(Item):
    """Hilera de indicadores IGA asociada a una dependencia."""
    def __init__(self, id: IdElemento, position: Point):
        super().__init__(id, TipoElemento.IGA, position)

    def serialize(self):
        return {**super().serialize(), "tipo": "IGA"}

    @classmethod
    def deserialize(cls, data, dependency):
        _, position, _ = Item._base(data, dependency)
        return cls(IdElemento("IGA", dependency), position)

def _validate_layout(dependencies):
    # Los elementos pueden compartir coordenadas o cruzarse; las relaciones de
    # conexión se determinan por puertos geométricos y no por ocupación de celdas.
    for dependency, items in dependencies.items():
        for item in items:
            if item.id.dep != dependency:
                raise ValueError(f"El elemento {item.id.id} está en la dependencia incorrecta.")
            if isinstance(item, Señal):
                associated = [track for track in dependencies[dependency]
                              if isinstance(track, SeccionVia)
                              and any(p.close_to(item.position)
                                      and a.close_to(item.rotation + Angle(math.pi))
                                      for p, a in track.get_outs())]
                if not associated:
                    raise ValueError(f"La señal {item.id.id} no coincide con una salida de vía.")


def serialize_layout(dependencies: Dict[str, List[Item]]) -> dict:
    _validate_layout(dependencies)
    return {"version": 3, "dependencias": {
        dep: {"elementos": [item.serialize() for item in items]}
        for dep, items in dependencies.items()
    }}


def deserialize_layout(data: dict) -> Dict[str, List[Item]]:
    if not isinstance(data, dict) or data.get("version") != 3:
        raise ValueError("El archivo no es un layout geométrico compatible (versión 3).")
    dependencies = data.get("dependencias")
    if not isinstance(dependencies, dict):
        raise ValueError("El mapa de dependencias no es válido.")
    result = {}
    for dependency, value in dependencies.items():
        if not isinstance(dependency, str) or not dependency.strip():
            raise ValueError("Hay un nombre de dependencia no válido.")
        records = value.get("elementos") if isinstance(value, dict) else None
        if not isinstance(records, list):
            raise ValueError(f"La lista de elementos de {dependency} no es válida.")
        result[dependency] = [Item.deserialize(record, dependency) for record in records]
    _validate_layout(result)
    return result
