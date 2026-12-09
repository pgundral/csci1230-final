# Final Project: Trees!

## [Demo Video](https://drive.google.com/file/d/1tShDui8CuST2-N73oZDZTudysVTDHlMO/view?usp=sharing)

## Features

The following features were added on to my existing code base for the Ray Tracer from Projects 2/3/4.

### L-system (⭐️⭐️)

I had to implement `Mesh` support first:
- `Mesh` (in `mesh.h` and `mesh.cpp`) reads the OBJ file into arrays of positions, normals, and texture coordinates and generates define `MeshTriangle`s that index into those arrays.
- In `RayTracer::prepareScene` we load each OBJ once and add them as `PreparedShape`s
- `Ray::intersectMesh` tests ray-triangle intersection in object-space. Just like the primitive tests, it records the hit triangle in `Intersection` and also includes weights for the corners for interpolating the normal later.

The L-system generates a tree. I created a class `LSystem` which handles generating a mesh ONCE _before_ rendering, and then we render as normal (above):
__NOTE__: This implementation is based off chapter 2 of _The Algorithmic Beauty of Plants_ at https://algorithmicbotany.org/papers/abop/abop-ch2.pdf
- I added a config section to the `.ini` files called `[Tree]` that I parsed and used throughout generation...
- `LSystem::Config` holds the `[Tree]` parameters read by `readTreeConfig` in `main.cpp`. These are iteration count, branch angle, length and radius scales, and the random seed.
- `LSystem::writeTree` starts with X and calls `expand` to apply the rule `X --> F/[+X]/[+X]/[~X]` once per iteration. 
    - First (`F`), we start at X and draw a branch/segment and then reduce our length/radius based on the rules.
    - Then, we TURN `/` by the angle we specified, SAVE `[` the state into the `Turtle`, TILT `+` by the branch angle, GROW `X` a branch, and RESTORE `]` the state.
    - For the last branch we tilt a bit LESS `~` so the tree continues "growing upward" alongside spreading out.
- Angles are varied randomly based on the random seed provided along with a `jitter` value.
- Whenever we have our starting and ending positions, we can use `addSegment` to build a branch by connecting two rings of vertices at each end. The ending ring is smaller to add a taper so the branches get smaller as we go up. 
- Finally, `addLeaves` adds a diamond shape leaf at each the terminal twig (an `X` that did not grow further)
- The `writeObj` helper exports the base tree and the leaves as _separate meshes_. This way, we can use `addTreeShape` in main to make `PreparedShape`s that have the flat brown and green colors defined _individually_.
- ... The existing renderer takes over from here.

### Bounding Volume Heirarchy (BVH) (⭐️⭐️⭐️⭐️)

For BVH acceleration, I added the `BVH` (`bvh.h` and `bvh.cpp`) class and `Bounds`:
- `Bounds` stores the minimum and maximum corners of an axis-aligned bounding box. `Bounds::entry` uses the slab test to find where a ray enters the box.
- `BVH::build` builds the tree. We split primitive shapes or mesh triangles into groups along the axis where their centers are most spread out. This is a top-down heuristic.
- `BVH::visit` does the acceleration. We shoot our ray and check the nearer child first. If we get a hit closer than the entry point of the farther child, we can skip the entire subtree
Then, I implemented the BVH logic in the original renderer from project 2/3/4 in `RayTracer`, `Mesh`, and `Ray`
- We check for acceleration to be enabled, then `RayTracer::prepareScene` builds a BVH `m_shapeBVH` over the shapes in _world space_. We also call `Mesh::buildBVH` to further subdivide meshes.
- Now, when we do `RayTracer::findHit`, we traverse the `m_shapeBVH` to find candidate shapes. Once in object space, for a mesh, `Ray::intersectMesh` traverses its _triangle_ BVH.
- Camera and reflection rays use HitQuery::Closest to keep the nearest intersection. Shadow rays use HitQuery::Any to stop as soon as they find a blocker within the distance to the light.

### Image Based Lighting (⭐️⭐️)

For image-based lighting, I added an `EnvironmentMap` class (in `environmentmap.h` and `environmentmap.cpp`) to interface with the HDR panorama images from AmbientCG.

- I added an `[Environment]` section to the `.ini` files for options. `readEnvironment` in `main.cpp` reads the image location, number of samples, and exposure into `RayTracer::Config`. 
- Just like everything else, `RayTracer::prepareScene` loads the map _once_ before rendering.
- `EnvironmentMap::sample` translates a given _world-space_ direction into the color of the light coming from that direction. We use the angle _around_ the up axis to find the column in the panorama and the angle on that axis to find the row. Then we blend the four neighboring pixels so we can account for bright spots/clouds.
- In `RayTracer::shadeHit`, we use `sampleHemisphere` to pick X random directions on the side of the surface facing its normal, making sure to sample directions closer to the normal _more_ often since those are more direct contributions to the lighting.
    - For shadows, we just call `RayTracer::isInShadow` for each direction. This uses the BVH `findHit` with `HitQuery::Any`, so it benefits from the acceleration. If a direction is blocked, then it is in shade and doesn't add to the lighting (skip, add 0). Otherwise, we get a color from `EnvironmentMap::sample` and add.
    - Now, we average over all the samples. __NOTE:__ This technically gives us soft shadows since we are sampling many directions instead of checking if a point behind an object/on the ground is _directly_ blocked. 
    - __NOTE:__ I was running into issues with little bright spots/pixels all over my image that managed to sample the sun while others nearby just didn't (example at `student_outputs/trees/testing/oak_ibl_rocks_bunny_day.png`). My solution was `EnvironmentMap::prepareDiffuse`, which splits out the brightest areas above a cutoff. Then, `sampleBright` (always) samples that extra light separately so the sun contributes in a "realistic" way (kind of like a directional/spot light).
- Finally, we multiply the resulting illumination by the surface’s diffuse color from `TextureMapper::diffuseColor` and send it to the existing lighting pipeline. This allowed me to switch IBL on and off and/or use regular lights in the scenefile where I wanted.
- As a final pass, if a camera ray or reflection ray misses _every_ object, `RayTracer::traceRay` samples the map directly in the ray’s direction (instead of just setting to black). This is how we see the sky all around the image.

## References
__Conceptual__

* _The Algorithmic Beauty of Plants_. [Chapter 2](https://algorithmicbotany.org/papers/abop/abop-ch2.pdf)

__Video Assets__

* Stardew Scroll Generator. [Link](https://www.kdau.com/scrollish/)
* Stardew Dialogue Generator. [Link](https://letter.rustpoint.com/letter/features/dialog-generator)
* Stardew Character Dialogue Generator. [Link](https://deathgenerator.com/#sv)
* The Sounds Resource (Stardew Valley). [Link](https://sounds.spriters-resource.com/pc_computer/stardewvalley/)
* Stardew Valley OST. [Link](https://www.youtube.com/watch?v=FQSHcl6TJb4&list=PLKDOdCjxOjzIFucHobwJpSK4-vAVXST90)

__3D Assets__

* Ambient CG (HDRIs and Textures). [Link](https://ambientcg.com/)
* Poly Pizza (Rock). [Link](https://poly.pizza/m/OQvi8PIZ40)
* Poly Pizza (Rabbit)...
    * Rabbit by Poly by Google [CC-BY] (https://creativecommons.org/licenses/by/3.0/) via Poly Pizza (https://poly.pizza/m/dyeBDJxhDwP)





