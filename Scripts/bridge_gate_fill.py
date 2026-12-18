"""Cool bounce on the upper storey. Keep the lower arch lit by the coals."""
import unreal as u
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_name()=='L_LudingBridge1935'
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
label='Bridge_Gate_EaveBounce'
position=u.Vector(9740,-300,915)
existing=[a for a in actors.get_all_level_actors() if a.get_actor_label()==label]
assert len(existing)<=1
a=existing[0] if existing else actors.spawn_actor_from_class(u.PointLight,position)
a.set_actor_label(label)
c=a.light_component
a.modify();c.modify()
c.set_mobility(u.ComponentMobility.MOVABLE)
a.set_actor_location(position,False,False)
c.set_cast_shadows(False)
c.set_intensity_units(u.LightUnits.CANDELAS)
c.set_intensity(480.0)
c.set_attenuation_radius(1250.)
c.set_source_radius(118.)
c.set_light_color(u.LinearColor(.34,.55,.89))
c.set_indirect_lighting_intensity(0.)
# Forward shading chooses a single directional key. Preserve the brighter
# overcast sun selected by the renderer when the priorities were equal.
sun=next(o for o in actors.get_all_level_actors() if o.get_actor_label()=='Light_StormOvercastSun')
sun.modify()
sun.light_component.modify()
sun.light_component.set_editor_property('forward_shading_priority',1)
assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
__result__=str([a.get_actor_label(),c.get_editor_property('intensity')])
