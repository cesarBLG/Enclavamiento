"""Shared label anchors for the editor canvas and SVG export."""

from math import cos, hypot, pi, radians, sin

from items import Aguja, Cruzamiento, CvLineal, Point, Señal, Topera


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
    if isinstance(item, Cruzamiento):
        point = item.position + crossing_label_center(item).get_rotated(item.rotation)
        return point.x, point.y
    if isinstance(item, Señal):
        return signal_label_anchor(item)
    if isinstance(item, Topera):
        # The name box continues the track past the bar and the triangle,
        # centred on the track's axis.
        angle = item.rotation.angle
        distance = topera_label_start(item) + label_background_width(item.id.id_corto) / 2
        return item.position.x + cos(angle) * distance, item.position.y + sin(angle) * distance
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


def label_between_branches(d1, d2, item_id, angle=0.0):
    """Centre of a label between two branches leaving the origin along unit
    vectors d1 and d2: on their bisector, the nearest point where the whole
    label box, turned by angle in this frame, clears both axes by
    TRAVESIA_LABEL_MARGIN."""
    bx, by = d1[0] + d2[0], d1[1] + d2[1]
    norm = hypot(bx, by)
    bx, by = bx / norm, by / norm
    # Signs of the side of each branch the sector lies on.
    lado = 1 if d1[0] * d2[1] - d1[1] * d2[0] > 0 else -1
    half_w = label_background_width(item_id) / 2
    half_h = LABEL_HEIGHT / 2
    ca, sa = cos(angle), sin(angle)
    corners = [(x * ca - y * sa, x * sa + y * ca)
               for x in (-half_w, half_w) for y in (-half_h, half_h)]
    t = 0.0
    while t < 500:
        cx, cy = bx * t, by * t
        if all(lado * (d1[0] * (cy + y) - d1[1] * (cx + x)) >= TRAVESIA_LABEL_MARGIN
               and -lado * (d2[0] * (cy + y) - d2[1] * (cx + x)) >= TRAVESIA_LABEL_MARGIN
               for x, y in corners):
            break
        t += 0.5
    return Point(bx * t, by * t)


def travesia_label_center(item):
    """Centre of a travesía half's label in its own frame: on the bisector of
    its straight and diverging branches, the nearest point where the whole
    label box (as label_angle turns it) clears both."""
    angle = radians(item.angulo)
    side = aguja_diverging_side(item)
    return label_between_branches((1.0, 0.0), (cos(angle), side * sin(angle)), item.id.id_corto,
                                  label_angle(item) - item.rotation.angle)


def crossing_label_center(item):
    """Centre of a crossing's label in its own frame, as a travesía's:
    between two of its branches, in one of the two sectors of the crossing
    angle, the one above the other in the drawing (the upper)."""
    angle = radians(item.angulo)
    d1, d2 = (1.0, 0.0), (cos(angle), sin(angle))
    bisector = Point(d1[0] + d2[0], d1[1] + d2[1]).get_rotated(item.rotation)
    if bisector.y > 0 or (abs(bisector.y) < 1e-9 and bisector.x > 0):
        d1, d2 = (-d1[0], -d1[1]), (-d2[0], -d2[1])
    return label_between_branches(d1, d2, item.id.id_corto, label_angle(item) - item.rotation.angle)


def branch_angles(item):
    """Drawing angles of a travesía half's or a crossing's two branches."""
    rot = item.rotation.angle
    if isinstance(item, Cruzamiento):
        return rot, rot + radians(item.angulo)
    return rot, rot + aguja_diverging_side(item) * radians(item.angulo)


# Gap between a CV's track axis and its name's background.
CV_LABEL_GAP = 6


def cv_label_top(item):
    """Top edge of a CV's name background relative to its anchor (on the
    track's axis): below the track, or above it for "encima"."""
    if getattr(item, "posicion_etiqueta", "debajo") == "encima":
        return -CV_LABEL_GAP - LABEL_HEIGHT
    return CV_LABEL_GAP


def label_angle(item):
    """Return the local track angle where this item's name is placed."""
    if isinstance(item, CvLineal):
        angle = item.get_linear_angle(item.offset).angle
    elif (isinstance(item, Cruzamiento) or (isinstance(item, Aguja) and item.is_travesia)) \
            and any(abs(sin(a)) < 1e-6 for a in branch_angles(item)):
        # A travesía or crossing with a level branch: its name level too.
        return 0.0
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


def signal_label_height(item):
    """Height of a signal's label background: the symbol's beside it, a
    text line's above or below it (no room is lost between the tracks)."""
    if getattr(item, "posicion_etiqueta", "izquierda") in ("encima", "debajo"):
        return LABEL_HEIGHT
    return SIGNAL_ICON_HEIGHT


def signal_label_vertical_offset(item):
    """Return the label background's top edge relative to its anchor."""
    position = getattr(item, "posicion_etiqueta", "izquierda")
    raw_angle = item.rotation.angle
    normalized_angle = label_angle(item)
    flipped = abs(((raw_angle - normalized_angle) % (2 * pi)) - pi) <= 1e-9
    if (position == "encima") != flipped and position in ("encima", "debajo"):
        return -signal_label_height(item)
    if position in ("encima", "debajo"):
        return 0
    return -SIGNAL_ICON_HEIGHT / 2


# A buffer stop (FinalVía) as the CTC shows it, outwards from the track's
# end: the white end bar, a yellow triangle pointing away from the track and the
# name, yellow on black.
# Half the height of a label's background: a buffer stop's name box is
# centred on the track with this top offset.
TOPERA_LABEL_TOP = -7
# Stroke width and half length of a buffer stop's end bar.
TOPERA_BAR_WIDTH = 5
TOPERA_BAR_HALF_LENGTH = 10
# Gap from the bar to the triangle, triangle's length along the track and
# half height, and gap from the triangle to the name box.
TOPERA_TRIANGLE_GAP = 3
TOPERA_TRIANGLE_LENGTH = 12
TOPERA_TRIANGLE_HALF_HEIGHT = 7
TOPERA_LABEL_GAP = 4
TOPERA_COLOR = "#ffff00"
TOPERA_BAR_COLOR = "#fff"
TOPERA_LABEL_BACKGROUND = "#000"


def topera_bar_distance(item):
    """Distance along the track, from the track's end, to the centre of the
    buffer stop's end bar: right at the end."""
    return TOPERA_BAR_WIDTH / 2


def topera_triangle_start(item):
    """Distance along the track, from the track's end, to the triangle's base."""
    return TOPERA_BAR_WIDTH + TOPERA_TRIANGLE_GAP


def topera_label_start(item):
    """Distance along the track, from the track's end, to the name box's
    inner edge: past the bar and the triangle."""
    return topera_triangle_start(item) + TOPERA_TRIANGLE_LENGTH + TOPERA_LABEL_GAP


def topera_length(item):
    """Length of the whole buffer stop drawing along the track, from the
    track's end to the name box's outer edge."""
    return topera_label_start(item) + label_background_width(item.id.id_corto)


def label_background_width(text):
    """Shared deterministic SVG/canvas label width, including side padding."""
    return len(text) * 7 + LABEL_SIDE_PADDING
