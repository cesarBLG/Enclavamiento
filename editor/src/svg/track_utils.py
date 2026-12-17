
import math
import re

def dot(v1, v2):
    """Calculates the dot product of two 2D vectors represented as tuples."""
    return v1[0] * v2[0] + v1[1] * v2[1]

def corte_recto(direccion, rotation=0.0, espejo=False):
    """Local cut direction (generate_track_points' vec_inicio/vec_fin) for
    an end cut "recto" in the drawing, not in the item's own axes: upright
    across a mostly level segment, level across a steep one, once the item
    is drawn mirrored (espejo: scale(1,-1)) and then turned by rotation
    (radians, as SVG rotate). The outer ends of a crossing or travesía
    must so meet the CVs and legs next to them, cut so in the drawing."""
    c, s = math.cos(rotation), math.sin(rotation)
    dx, dy = direccion[0], -direccion[1] if espejo else direccion[1]
    wx, wy = c * dx - s * dy, s * dx + c * dy
    bx, by = (1.0, 0.0) if abs(wy) < abs(wx) else (0.0, 1.0)
    lx, ly = c * bx + s * by, -s * bx + c * by
    return (lx, -ly if espejo else ly)

def generate_track_points(points, generator=[-4.5, -3.5, -3.5, -2.5, -2.5, 2.5, 2.5, 3.5, 3.5, 4.5, -1.25, 1.25], *, inicio_recto=True, fin_recto=True, vec_inicio=None, vec_fin=None):
    npoints = len(points)
    coords = []
    
    for i in range(npoints):
        if i > 0:
            # Calculate vector to previous point
            vecprev = (points[i][0] - points[i-1][0], points[i][1] - points[i-1][1])
            mag_vecprev = math.sqrt(dot(vecprev, vecprev))  # magnitude of vecprev
            vecprev = (vecprev[0] / mag_vecprev, vecprev[1] / mag_vecprev)  # normalize

        if i < npoints - 1:
            # Calculate vector to next point
            vecnext = (points[i+1][0] - points[i][0], points[i+1][1] - points[i][1])
            mag_vecnext = math.sqrt(dot(vecnext, vecnext))  # magnitude of vecnext
            vecnext = (vecnext[0] / mag_vecnext, vecnext[1] / mag_vecnext)  # normalize

        if i == 0:
            # For the first point, use normal vector n0
            if inicio_recto:
                if abs(vecnext[1]) < abs(vecnext[0]):
                    bisec = (1,0)
                else:
                    bisec = (0,1)
            elif vec_inicio:
                bisec = vec_inicio
            else:
                bisec = vecnext
            normal = (-bisec[1], bisec[0])  # Perpendicular to bisec
            cosang = dot(vecnext, bisec)
        elif i == npoints - 1:
            if fin_recto:
                if abs(vecprev[1]) < abs(vecprev[0]):
                    bisec = (1,0)
                else:
                    bisec = (0,1)
            elif vec_fin:
                bisec = vec_fin
            else:
                bisec = vecprev
            # For the last point, use normal vector n1
            normal = (-bisec[1], bisec[0])  # Perpendicular to bisec
            cosang = dot(vecprev, bisec)
        else:
            # For middle points, calculate the bisector of the vectors
            bisec = (vecnext[0] + vecprev[0], vecnext[1] + vecprev[1])
            normal = (-bisec[1], bisec[0])  # Perpendicular to bisec
            cosang = dot(bisec, vecprev)

        # Generate new coordinates based on the normal and cosang
        newcoords = []
        for p in generator:
            new_x = points[i][0] + normal[0] * p / cosang
            new_y = points[i][1] + normal[1] * p / cosang
            newcoords.append((new_x, new_y))

        coords.append(newcoords)

    return coords

def generate_path_from_coords(coords):
    instrs = []
    npoints = len(coords)
    for i in range(0, len(coords[0]), 2):
        prev = coords[0][i]
        instr = f"M {prev[0]} {prev[1]} "
        for j in range(1, 2*npoints):
            if j < npoints:
                c = coords[j][i]
            else:
                c = coords[2*npoints-j-1][i+1]
            vec = (c[0]-prev[0], c[1]-prev[1])
            prev = c
            if abs(vec[0]) < 1e-8:
                instr += f'V {c[1]} '
            elif abs(vec[1]) < 1e-8:
                instr += f'H {c[0]} '
            else:
                instr += f'L {c[0]} {c[1]} '
        instr += "Z"
        instrs.append(instr)
    return instrs
    