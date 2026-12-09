"""Export the DogBiscuit mesh defined by create_biscuit.py without Blender."""

import math
import os


def bone_contour_2d():
    shaft_h = 0.044
    knob_cx = 0.148
    knob_cz = 0.052
    knob_r = 0.058
    right = []

    for k in range(4):
        t = k / 4.0
        right.append((0.098 * t, shaft_h + 0.004 * t * t))

    for k in range(11):
        t = k / 10.0
        angle = math.radians(150.0 + (-32.0 - 150.0) * t)
        right.append((knob_cx + math.cos(angle) * knob_r,
                      knob_cz + math.sin(angle) * knob_r))

    right.append((knob_cx + knob_r * 0.72, 0.0))
    for k in range(11):
        t = k / 10.0
        angle = math.radians(32.0 + (-150.0 - 32.0) * t)
        right.append((knob_cx + math.cos(angle) * knob_r,
                      -knob_cz + math.sin(angle) * knob_r))

    for k in range(1, 4):
        t = 1.0 - k / 4.0
        right.append((0.098 * t, -(shaft_h + 0.004 * t * t)))

    points = right + [(-x, z) for x, z in reversed(right[1:])]
    area = sum(
        points[i][0] * points[(i + 1) % len(points)][1]
        - points[(i + 1) % len(points)][0] * points[i][1]
        for i in range(len(points))
    )
    if area < 0.0:
        points.reverse()
    return points


def polygon_normal(face, vertices):
    normal = [0.0, 0.0, 0.0]
    for i, index in enumerate(face):
        current = vertices[index]
        following = vertices[face[(i + 1) % len(face)]]
        normal[0] += (current[1] - following[1]) * (current[2] + following[2])
        normal[1] += (current[2] - following[2]) * (current[0] + following[0])
        normal[2] += (current[0] - following[0]) * (current[1] + following[1])
    length = math.sqrt(sum(component * component for component in normal))
    return [component / length for component in normal] if length > 1e-12 else [0.0, 1.0, 0.0]


def build_mesh():
    contour = bone_contour_2d()
    front_rings = [
        (1.000, 0.000),
        (0.965, 0.024),
        (0.870, 0.042),
        (0.680, 0.044),
        (0.360, 0.046),
    ]
    ring_specs = [(scale, -offset) for scale, offset in reversed(front_rings[1:])]
    ring_specs.extend(front_rings)

    raw_vertices = []
    for scale, y in ring_specs:
        raw_vertices.extend((x * scale, y, z * scale) for x, z in contour)

    point_count = len(contour)
    ring_count = len(ring_specs)
    faces = []
    for ring in range(ring_count - 1):
        first = ring * point_count
        second = (ring + 1) * point_count
        for i in range(point_count):
            next_i = (i + 1) % point_count
            faces.append((first + i, second + i, second + next_i, first + next_i))

    back_center = len(raw_vertices)
    raw_vertices.append((0.0, -0.047, 0.0))
    front_center = len(raw_vertices)
    raw_vertices.append((0.0, 0.047, 0.0))
    back_ring = 0
    front_ring = (ring_count - 1) * point_count
    for i in range(point_count):
        next_i = (i + 1) % point_count
        faces.append((back_center, back_ring + i, back_ring + next_i))
        faces.append((front_center, front_ring + next_i, front_ring + i))

    width = max(x for x, _, _ in raw_vertices) - min(x for x, _, _ in raw_vertices)
    scale_factor = 0.43 / width
    vertices = [(x * scale_factor, y * scale_factor, z * scale_factor)
                for x, y, z in raw_vertices]

    max_x = max(abs(x) for x, _, _ in raw_vertices)
    max_z = max(abs(z) for _, _, z in raw_vertices)
    texcoords = []
    for x, y, z in raw_vertices:
        u = 0.5 + 0.44 * (x / max_x)
        v = 0.5 + 0.44 * (z / max_z)
        edge_push = 1.0 - min(1.0, abs(y) / 0.045)
        u = 0.5 + (u - 0.5) * (1.0 + 0.14 * edge_push)
        v = 0.5 + (v - 0.5) * (1.0 + 0.14 * edge_push)
        texcoords.append((max(0.01, min(0.99, u)), max(0.01, min(0.99, v))))

    normal_sums = [[0.0, 0.0, 0.0] for _ in vertices]
    for face in faces:
        normal = polygon_normal(face, vertices)
        for index in face:
            for axis in range(3):
                normal_sums[index][axis] += normal[axis]
    normals = []
    for normal in normal_sums:
        length = math.sqrt(sum(component * component for component in normal))
        normals.append([component / length for component in normal] if length > 1e-12 else [0.0, 1.0, 0.0])

    triangles = []
    for face in faces:
        for i in range(1, len(face) - 1):
            triangles.append((face[0], face[i], face[i + 1]))
    return vertices, texcoords, normals, triangles


def main():
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    output = os.path.join(root, "assets", "models", "items", "biscuit.obj")
    vertices, texcoords, normals, triangles = build_mesh()
    with open(output, "w", encoding="ascii", newline="\n") as obj:
        obj.write("mtllib biscuit.mtl\no DogBiscuit\nusemtl Mat_Biscuit\ns 1\n")
        for x, y, z in vertices:
            obj.write("v {:.9f} {:.9f} {:.9f}\n".format(x, y, z))
        for u, v in texcoords:
            obj.write("vt {:.9f} {:.9f}\n".format(u, v))
        for x, y, z in normals:
            obj.write("vn {:.9f} {:.9f} {:.9f}\n".format(x, y, z))
        for a, b, c in triangles:
            a += 1
            b += 1
            c += 1
            obj.write("f {0}/{0}/{0} {1}/{1}/{1} {2}/{2}/{2}\n".format(a, b, c))
    print("Exported DogBiscuit mesh: {} triangles -> {}".format(len(triangles), output))


if __name__ == "__main__":
    main()