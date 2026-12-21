# tools/blender_gen/materials.py
# Standardized PBR automotive materials mapped cleanly by kitbuild.cpp into vehgen Material roles & flags.
import bpy

def make_pbr(name, base=(0.5, 0.5, 0.5, 1.0), metallic=0.0, roughness=0.4,
             clearcoat=0.0, clearcoat_rough=0.03, alpha=1.0, transmission=0.0,
             emissive=(0.0, 0.0, 0.0), emissive_strength=0.0):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    bsdf.inputs["Base Color"].default_value = base
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = clearcoat
        bsdf.inputs["Coat Roughness"].default_value = clearcoat_rough
    elif "Clearcoat" in bsdf.inputs:
        bsdf.inputs["Clearcoat"].default_value = clearcoat
        bsdf.inputs["Clearcoat Roughness"].default_value = clearcoat_rough

    if transmission > 0.0:
        if "Transmission Weight" in bsdf.inputs:
            bsdf.inputs["Transmission Weight"].default_value = transmission
        elif "Transmission" in bsdf.inputs:
            bsdf.inputs["Transmission"].default_value = transmission

    if alpha < 0.999:
        bsdf.inputs["Alpha"].default_value = alpha
        if hasattr(mat, "blend_method"):
            mat.blend_method = 'BLEND'
        if hasattr(mat, "surface_render_method"):
            mat.surface_render_method = 'BLENDED'

    if emissive_strength > 0.0:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (emissive[0], emissive[1], emissive[2], 1.0)
            bsdf.inputs["Emission Strength"].default_value = emissive_strength
        elif "Emission" in bsdf.inputs:
            bsdf.inputs["Emission"].default_value = (emissive[0], emissive[1], emissive[2], 1.0)
    return mat


def create_library_materials(paint_rgb=(0.14, 0.16, 0.19), trim_dark=(0.035, 0.036, 0.040),
                             leather_rgb=(0.24, 0.13, 0.07), caliper_rgb=(0.72, 0.06, 0.04)):
    M = {}
    # Body paint & jambs (R_PAINT)
    M["Paint_Body"] = make_pbr("Paint_Body", (*paint_rgb, 1.0), metallic=0.72, roughness=0.28, clearcoat=1.0, clearcoat_rough=0.02)
    M["Door_Jamb_Paint"] = make_pbr("Door_Jamb_Paint", (paint_rgb[0]*0.45, paint_rgb[1]*0.45, paint_rgb[2]*0.45, 1.0),
                                    metallic=0.5, roughness=0.42, clearcoat=0.5)
    # Lower cladding / splitter / diffuser (R_BODY_TRIM)
    M["BodyTrim_Cladding"] = make_pbr("BodyTrim_Cladding", (*trim_dark, 1.0), metallic=0.06, roughness=0.48)
    # Bright trim / chrome (R_BRIGHT)
    M["Chrome"] = make_pbr("Chrome", (0.86, 0.88, 0.90, 1.0), metallic=1.0, roughness=0.08, clearcoat=0.4)
    # Exterior dark plastics, pillars, recesses, liners
    M["Plastic_Black_Gloss"] = make_pbr("Plastic_Black_Gloss", (0.012, 0.012, 0.014, 1.0), metallic=0.0, roughness=0.08, clearcoat=1.0, clearcoat_rough=0.02)
    M["Plastic_Black_Satin"] = make_pbr("Plastic_Black_Satin", (0.030, 0.031, 0.034, 1.0), metallic=0.04, roughness=0.46)
    M["Carbon_Fibre"] = make_pbr("Carbon_Fibre", (0.055, 0.058, 0.064, 1.0), metallic=0.28, roughness=0.28, clearcoat=1.0, clearcoat_rough=0.03)
    M["Panel_Gap"] = make_pbr("Panel_Gap", (0.005, 0.005, 0.006, 1.0), metallic=0.0, roughness=0.90)
    M["Wheelhouse_Liner"] = make_pbr("Wheelhouse_Liner", (0.018, 0.018, 0.020, 1.0), metallic=0.0, roughness=0.88)
    M["Undertray"] = make_pbr("Undertray", (0.024, 0.025, 0.027, 1.0), metallic=0.05, roughness=0.72)
    M["Alu_Exhaust"] = make_pbr("Alu_Exhaust", (0.76, 0.77, 0.79, 1.0), metallic=1.0, roughness=0.18)
    M["Exhaust_Inner"] = make_pbr("Exhaust_Inner", (0.012, 0.012, 0.012, 1.0), metallic=0.2, roughness=0.85)
    M["Grille_Backing"] = make_pbr("Grille_Backing", (0.010, 0.010, 0.012, 1.0), metallic=0.10, roughness=0.78)
    M["Mirror_Glass"] = make_pbr("Mirror_Glass", (0.90, 0.93, 0.95, 1.0), metallic=1.0, roughness=0.02)

    # Automotive glazing (R_GLASS)
    M["Glass_Windscreen"] = make_pbr("Glass_Windscreen", (0.04, 0.055, 0.06, 1.0), metallic=0.0, roughness=0.03,
                                     clearcoat=1.0, clearcoat_rough=0.01, alpha=0.30, transmission=0.85)
    M["Glass_Side"] = make_pbr("Glass_Side", (0.035, 0.045, 0.05, 1.0), metallic=0.0, roughness=0.03,
                               clearcoat=1.0, clearcoat_rough=0.01, alpha=0.36, transmission=0.80)

    # Multi-layer lamp materials
    M["Lamp_Housing_Dark"] = make_pbr("Lamp_Housing_Dark", (0.015, 0.016, 0.018, 1.0), metallic=0.25, roughness=0.26, clearcoat=0.5)
    M["Lamp_Reflector"] = make_pbr("Lamp_Reflector", (0.88, 0.90, 0.93, 1.0), metallic=1.0, roughness=0.07)
    M["Lamp_DRL"] = make_pbr("Lamp_DRL", (0.96, 0.97, 1.0, 1.0), metallic=0.0, roughness=0.15,
                             emissive=(1.0, 0.97, 0.92), emissive_strength=2.0)
    M["Lamp_Low"] = make_pbr("Lamp_Low", (0.88, 0.92, 0.98, 1.0), metallic=0.1, roughness=0.10,
                             emissive=(1.0, 0.95, 0.86), emissive_strength=1.0)
    M["Lamp_High"] = make_pbr("Lamp_High", (0.90, 0.93, 0.98, 1.0), metallic=0.1, roughness=0.10,
                              emissive=(1.0, 0.95, 0.86), emissive_strength=1.0)
    M["Lamp_Tail"] = make_pbr("Lamp_Tail", (0.55, 0.02, 0.02, 1.0), metallic=0.0, roughness=0.14,
                              emissive=(1.0, 0.03, 0.015), emissive_strength=1.5)
    M["Lamp_Brake"] = make_pbr("Lamp_Brake", (0.65, 0.02, 0.02, 1.0), metallic=0.0, roughness=0.12,
                               emissive=(1.0, 0.02, 0.01), emissive_strength=1.0)
    M["Lamp_Turn"] = make_pbr("Lamp_Turn", (0.78, 0.32, 0.02, 1.0), metallic=0.0, roughness=0.16,
                              emissive=(1.0, 0.42, 0.04), emissive_strength=1.0)
    M["Lamp_Reverse"] = make_pbr("Lamp_Reverse", (0.85, 0.87, 0.90, 1.0), metallic=0.1, roughness=0.15,
                                 emissive=(1.0, 1.0, 1.0), emissive_strength=1.0)
    M["Lens_Clear"] = make_pbr("Lens_Clear", (0.06, 0.07, 0.08, 1.0), metallic=0.0, roughness=0.02,
                               clearcoat=1.0, clearcoat_rough=0.01, alpha=0.16, transmission=0.92)
    M["Lens_Red"] = make_pbr("Lens_Red", (0.28, 0.015, 0.015, 1.0), metallic=0.0, roughness=0.03,
                             clearcoat=1.0, clearcoat_rough=0.01, alpha=0.34, transmission=0.78)

    # Interior materials (R_LEATHER, MF_SCREEN)
    M["Leather_Main"] = make_pbr("Leather_Main", (*leather_rgb, 1.0), metallic=0.0, roughness=0.44)
    M["Leather_Secondary"] = make_pbr("Leather_Secondary", (leather_rgb[0]*0.32, leather_rgb[1]*0.32, leather_rgb[2]*0.32, 1.0),
                                      metallic=0.0, roughness=0.48)
    M["Dash_Soft"] = make_pbr("Dash_Soft", (0.045, 0.046, 0.050, 1.0), metallic=0.0, roughness=0.58)
    M["Headliner_Alcantara"] = make_pbr("Headliner_Alcantara", (0.065, 0.065, 0.070, 1.0), metallic=0.0, roughness=0.82)
    M["Carpet"] = make_pbr("Carpet", (0.032, 0.032, 0.036, 1.0), metallic=0.0, roughness=0.92)
    M["Screen_UI"] = make_pbr("Screen_UI", (0.04, 0.08, 0.14, 1.0), metallic=0.0, roughness=0.10,
                              emissive=(0.12, 0.36, 0.68), emissive_strength=0.8)

    # Wheels, tyres & brakes (R_RIM, R_CALIPER)
    M["Tyre_Rubber"] = make_pbr("Tyre_Rubber", (0.026, 0.027, 0.029, 1.0), metallic=0.0, roughness=0.78)
    M["Rim_Main"] = make_pbr("Rim_Main", (0.72, 0.74, 0.77, 1.0), metallic=1.0, roughness=0.20, clearcoat=0.6)
    M["Rim_Barrel_Dark"] = make_pbr("Rim_Barrel_Dark", (0.10, 0.105, 0.115, 1.0), metallic=0.85, roughness=0.34)
    M["Brake_Disc"] = make_pbr("Brake_Disc", (0.52, 0.53, 0.55, 1.0), metallic=0.95, roughness=0.30)
    M["Alu_Satin"] = make_pbr("Alu_Satin", (0.28, 0.29, 0.31, 1.0), metallic=0.90, roughness=0.36)
    M["Caliper_Main"] = make_pbr("Caliper_Main", (*caliper_rgb, 1.0), metallic=0.15, roughness=0.24, clearcoat=1.0, clearcoat_rough=0.04)
    return M
