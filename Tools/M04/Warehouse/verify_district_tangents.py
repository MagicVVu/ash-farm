"""Check the six imported district meshes in UE with -run=pythonscript -NullRHI."""

from math import hypot

import unreal as ue


DISTRICTS = ("Downtown", "Midtown", "Harlem", "Brooklyn", "Queens", "Bronx")


def valid_frame(normal, tangent):
    nx, ny, nz = normal.to_tuple()
    tx, ty, tz = tangent.tangent_x.to_tuple()
    # UE reconstructs the bitangent from the packed axes and a handedness sign.
    # The sign does not affect length. Allow for 8-bit normal quantization.
    length_y = hypot(ny * tz - nz * ty, nz * tx - nx * tz, nx * ty - ny * tx)
    return (0.95 < hypot(nx, ny, nz) < 1.05 and 0.95 < hypot(tx, ty, tz) < 1.05
            and 0.95 < length_y < 1.05)


def check_mesh(mesh):
    triangles = vertices = invalid = 0
    # The editor already holds the CPU buffers. Grant the section reader access
    # only for this inspection, without rebuilding or saving the asset.
    access = mesh.get_editor_property("allow_cpu_access")
    notify = ue.PropertyAccessChangeNotifyMode.NEVER
    mesh.set_editor_property("allow_cpu_access", True, notify_mode=notify)
    try:
        for section in range(mesh.get_num_sections(0)):
            points, indices, normals, _, tangents = ue.ProceduralMeshLibrary.get_section_from_static_mesh(
                mesh, 0, section)
            if len(indices) % 3 or not len(points) == len(normals) == len(tangents):
                raise RuntimeError(f"{mesh.get_name()} section {section}: incomplete render data")
            triangles += len(indices) // 3
            vertices += len(points)
            bad = sum(not valid_frame(n, t) for n, t in zip(normals, tangents))
            if bad:
                ue.log_error(f"{mesh.get_name()} section {section}: {bad} invalid tangent frames")
                invalid += bad
    finally:
        mesh.set_editor_property("allow_cpu_access", access, notify_mode=notify)
    if not vertices or not triangles or triangles != mesh.get_num_triangles(0):
        raise RuntimeError(f"{mesh.get_name()}: incomplete LOD 0")
    ue.log(f"{mesh.get_name()}: {triangles} triangles, {vertices} vertices, {invalid} invalid frames")
    return invalid


failures = 0
for district in DISTRICTS:
    path = "/Game/0_/Warehouse/Greyline/Meshes/SM_NY_" + district
    asset = ue.load_asset(path)
    if not isinstance(asset, ue.StaticMesh):
        raise RuntimeError(f"Missing district mesh {path}")
    failures += check_mesh(asset)
if failures:
    raise RuntimeError(f"Found {failures} invalid tangent frames")
ue.log("DISTRICT_TANGENTS PASS")
