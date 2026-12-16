"""Shared label anchors for the editor canvas and SVG export."""

from math import cos, hypot, pi, radians, sin

from items import Aguja, CvLineal, Point, Señal, Topera


# Dimensions declared by editor/symbols/señal.svg (SVG user units).
SIGNAL_ICON_WIDTH = 51.75
SIGNAL_ICON_HEIGHT = 22.5
LABEL_SIDE_PADDING = 4
LABEL_FONT_SIZE = 12
LABEL_HEIGHT = 14


def signal_foot_position(item):
    normal = Point(sin(item.rotation.angle), -cos(item.rotation.angle))
    return item.position + normal * item.offset_pie


def signal_label_anchor(item):
    """Return the name anchor in the signal's local symbol coordinates."""
    angle = item.rotation.angle
    ux, uy = cos(angle), sin(angle)
    foot = signal_foot_position(item)
    position = getattr(item, "posicion_etiqueta", "izquierda")
    offsets = {
        "derecha": (SIGNAL_ICON_WIDTH, -SIGNAL_ICON_HEIGHT / 2),
        "izquierda": (0, -SIGNAL_ICON_HEIGHT / 2),
        "encima": (SIGNAL_ICON_WIDTH / 2, -SIGNAL_ICON_HEIGHT),
        "debajo": (SIGNAL_ICON_WIDTH / 2, 0),
    }
    local_x, local_y = offsets[position]
    return (
        foot.x + ux * local_x - uy * local_y,
        foot.y + uy * local_x + ux * local_y,
    )


def label_anchor(item):
    """Return the label center, except signal labels use their left edge."""
    if isinstance(item, CvLineal):
        center = item.get_linear_position(item.offset)
        point = item.position + center.get_rotated(item.rotation)
        return point.x, point.y
    if isinstance(item, Aguja):
        if item.is_travesia:
            point = item.position + travesia_label_center(item).get_rotated(item.rotation)
            return point.x, point.y
        return item.position.x, item.position.y
    if isinstance(item, Señal):
        return signal_label_anchor(item)
    if isinstance(item, Topera):
        # The name box continues the track: its inner edge at the track's
        # end, centred on the track's axis.
        angle = item.rotation.angle
        half = label_background_width(item.id.id_corto) / 2
        return item.position.x + cos(angle) * half, item.position.y + sin(angle) * half
    raise TypeError(f"No hay posición de etiqueta para {type(item).__name__}.")


# Clearance between a travesía's label box and the axis of its branches:
# half the drawn track's width plus a small gap.
TRAVESIA_LABEL_MARGIN = 6.5


def aguja_diverging_side(item):
    """Side of the junction's diverging branch in its own (unrotated) frame:
    1 towards local +y, -1 towards local -y."""
    if item.is_travesia:
        # The travesía symbol is mirrored when the branch ends below the axis.
        return -1 if item.points_invertida[-1].y < 0 else 1
    side = item.points_invertida[0].y - item.points_normal[0].y
    if abs(side) < 1e-9:
        side = item.points_invertida[-1].y - item.points_normal[0].y
    return -1 if side < 0 else 1


def aguja_label_offset(item):
    """Top edge of a junction's label box relative to its anchor, in the
    label's frame: on the side opposite the diverging branch, and centred on
    the anchor for a travesía (its anchor lies between both branches)."""
    if item.is_travesia:
        return -LABEL_HEIGHT / 2
    side = aguja_diverging_side(item)
    # The label is drawn upright: its frame may be the junction's turned by pi.
    if cos(item.rotation.angle - label_angle(item)) < 0:
        side = -side
    return -LABEL_HEIGHT - 5 if side > 0 else 5


def travesia_label_center(item):
    """Centre of a travesía half's label in its own frame: on the bisector of
    its straight and diverging branches, the nearest point where the whole
    label box clears both."""
    angle = radians(item.angulo)
    side = aguja_diverging_side(item)
    dx, dy = cos(angle), side * sin(angle)
    bx, by = 1 + dx, dy
    norm = hypot(bx, by)
    bx, by = bx / norm, by / norm
    half_w = label_background_width(item.id.id_corto) / 2
    half_h = LABEL_HEIGHT / 2
    corners = [(sx * half_w, sy * half_h) for sx in (-1, 1) for sy in (-1, 1)]
    t = 0.0
    while t < 500:
        cx, cy = bx * t, by * t
        if all(side * (cy + y) >= TRAVESIA_LABEL_MARGIN
               and side * ((cx + x) * dy - (cy + y) * dx) >= TRAVESIA_LABEL_MARGIN
               for x, y in corners):
            break
        t += 0.5
    return Point(bx * t, by * t)


def label_angle(item):
    """Return the local track angle where this item's name is placed."""
    if isinstance(item, CvLineal):
        angle = item.get_linear_angle(item.offset).angle
    else:
        angle = item.rotation.angle
    while angle > pi / 2:
        angle -= pi
    while angle <= -pi / 2:
        angle += pi
    return angle


def label_text_anchor(item):
    """Return the horizontal alignment needed at the label anchor."""
    if not isinstance(item, Señal):
        return "middle"
    raw_angle = item.rotation.angle
    normalized_angle = label_angle(item)
    angle_delta = (raw_angle - normalized_angle) % (2 * pi)
    position = getattr(item, "posicion_etiqueta", "izquierda")
    flipped = abs(angle_delta - pi) <= 1e-9
    if position == "izquierda":
        return "start" if flipped else "end"
    if position == "derecha":
        return "end" if flipped else "start"
    # Above and below, center the label on the symbol's width.
    return "middle"


def signal_label_vertical_offset(item):
    """Return the label background's top edge relative to its anchor."""
    position = getattr(item, "posicion_etiqueta", "izquierda")
    raw_angle = item.rotation.angle
    normalized_angle = label_angle(item)
    flipped = abs(((raw_angle - normalized_angle) % (2 * pi)) - pi) <= 1e-9
    if (position == "encima") != flipped and position in ("encima", "debajo"):
        return -SIGNAL_ICON_HEIGHT
    if position in ("encima", "debajo"):
        return 0
    return -SIGNAL_ICON_HEIGHT / 2


# Half the height of a label's background: a buffer stop's name box is
# centred on the track with this top offset.
TOPERA_LABEL_TOP = -7
# Stroke width of a buffer stop's end bar.
TOPERA_BAR_WIDTH = 5


def topera_bar_distance(item):
    """Distance along the track, from the track's end, to the centre of the
    buffer stop's end bar: just beyond its name box."""
    return label_background_width(item.id.id_corto) + TOPERA_BAR_WIDTH / 2


def label_background_width(text):
    """Shared deterministic SVG/canvas label width, including side padding."""
    return len(text) * 7 + LABEL_SIDE_PADDING
