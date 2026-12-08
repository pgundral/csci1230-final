## Project 6: Final Project Gear Up

The project handout can be found [here](https://cs1230.graphics/projects/final/gear-up).

## Test Cases

Insert your test cases here. Be sure to include images/videos as needed!

### Acceleration Structures

| File / Method to Produce Output | Basic Rendering | Using BVH Acceleration |
| :--- | :---: | :---: |
| **Camera Inside**<br/>Input: `unit_sphere_inside.json`<br/> BVH should work even if we are inside the object | ![Sphere interior, linear](student_outputs/bvh/sphere_inside_linear.png) | ![Sphere interior, BVH](student_outputs/bvh/sphere_inside_bvh.png) |
| **Transformed Shapes**<br/>Input: `parse_matrix.json`<br/>BVH shouldn't impact the size/position of our shapes | ![Transformed shapes, linear](student_outputs/bvh/matrix_shapes_linear.png) | ![Transformed shapes, BVH](student_outputs/bvh/matrix_shapes_bvh.png) |
| **Recursive Spheres**<br/>Input: `recursive_sphere_4.json`<br/> BVH should speed up rendering with many objects. | ![Recursive spheres, linear](student_outputs/bvh/recursive_spheres_linear.png) | ![Recursive spheres, BVH](student_outputs/bvh/recursive_spheres_bvh.png) |
| **Mesh Support**<br/>Input: `bunny_mesh.json`<br/> Tests OBJ mesh support and speed up from BVH | ![Bunny mesh, linear](student_outputs/bvh/bunny_mesh_linear.png) | ![Bunny mesh, BVH](student_outputs/bvh/bunny_mesh_bvh.png) |
| **Shadow Case**<br/>Input: `shadow_special_case.json`<br/> BVH still works with shadow edge cases| ![Point-light shadow, linear](student_outputs/bvh/point_shadow_linear.png) | ![Point-light shadow, BVH](student_outputs/bvh/point_shadow_bvh.png) |
| **Mirror!**<br/>Input: `reflections_basic.json`<br/> BVH doesn't mess up lighting/reflections | ![Mirror reflection, linear](student_outputs/bvh/mirror_linear.png) | ![Mirror reflection, BVH](student_outputs/bvh/mirror_bvh.png) |

### L-System Trees

| Initial Parameters | Output |
| :--- | :--- |
| **Single Trunk**<br/>Input: `single_trunk.ini`<br/>Parameters: `iterations=0`, `sides=3`, `leaves=false`<br/> Base test with no depth iterations. Should produce a tapered triangular trunk with no branches or leaves. | ![Single triangular trunk](student_outputs/trees/tree_single_trunk.png) |
| **One Iteration**<br/>Input: `symmetric_fork.ini`<br/>Parameters: `iterations=1`, `divergence=120`, `jitter=0`, `leaves=false`<br/> Single iteration test that should produce three equally spaced branches from the trunk. No leaves. |  ![Bare tree with one three-way fork](student_outputs/trees/tree_symmetric_fork.png) |
| **Basic Tree**<br/>Input: `oak.ini`<br/>Parameters: `iterations=4`, `sides=8`, `branch-angle=52`, `seed=17`<br/> A basic oak-like tree with more iterations and rounder limbs. Also includes leaves!! | ![Default oak](student_outputs/trees/oak.png) |
| **High Spread**<br/>Input: `spreading_oak.ini`<br/>Parameters: `branch-angle=75`, `jitter=15`, `seed=42`<br/> Uses max branch angle and jitter to produce a spread out/messy tree. This should look horrible but still function. | ![Spreading oak](student_outputs/trees/tree_spreading_oak.png) |
| **Dense Tree**<br/>Input: `dense_crown.ini`<br/>Parameters: `iterations=6`, `sides=16`, `seed=1000000`<br/> Tests maximum iteration depth to produce a dense/complex tree with hundreds of branches andleaves. | ![Oak with dense crown](student_outputs/trees/tree_dense_crown.png) |
| **Invalid depth**<br/>Input: `invalid_depth.ini`<br/>Parameter: `iterations=7`<br/> Uses too high of an iteration (this can be adjusted though). Should throw an error | Error thrown! |
| **Invalid radius**<br/>Input: `invalid_radius.ini`<br/>Parameter: `trunk-radius=0` <br/> Uses an invalid radius. Should throw an error | Error thrown!|

### Design Choices
I had to implement `Mesh` support first:
- `Mesh` (in `mesh.h` and `mesh.cpp`) reads the OBJ file into arrays of positions, normals, and texture coordinates and generates define `MeshTriangle`s that index into those arrays.
- In `RayTracer::prepareScene` we load each OBJ once and add them as `PreparedShape`s
- `Ray::intersectMesh` tests ray-triangle intersection in object-space. Just like the primitive tests, it records the hit triangle in `Intersection` and also includes weights for the corners for interpolating the normal later.

For BVH acceleration, I added the `BVH` (`bvh.h` and `bvh.cpp`) class and `Bounds`:
- `Bounds` stores the minimum and maximum corners of an axis-aligned bounding box. `Bounds::entry` uses the slab test to find where a ray enters the box.
- `BVH::build` builds the tree. We split primitive shapes or mesh triangles into groups along the axis where their centers are most spread out
- `BVH::visit` does the acceleration. We shoot our ray and check the nearer child first. If we get a hit closer than the entry point of the farther child, we can skip the entire subtree
Then, I implemented the BVH logic in the original renderer from project 2/3/4 in `RayTracer`, `Mesh`, and `Ray`
- We check for acceleration to be enabled, then `RayTracer::prepareScene` builds a BVH `m_shapeBVH` over the shapes in _world space_. We also call `Mesh::buildBVH` to further subdivide meshes.
- Now, when we do `RayTracer::findHit`, we traverse the `m_shapeBVH` to find candidate shapes. Once in object space, for a mesh, `Ray::intersectMesh` traverses its _triangle_ BVH.
- Camera and reflection rays use HitQuery::Closest to keep the nearest intersection. Shadow rays use HitQuery::Any to stop as soon as they find a blocker within the distance to the light.

The final part of the project is the L-system which generates a tree. I created a class `LSystem` which handles generating a mesh ONCE _before_ rendering, and then we render as normal (above):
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


### Collaboration/References

I used chapter 2 (Modeling trees) of _The Algorithmic Beauty of Plants_ to help me implement the L-system for making a tree. Link: https://algorithmicbotany.org/papers/abop/abop-ch2.pdf

### Known Bugs

### Extra Credit

I implemented the BVH acceleration structure (80 pts) and an L-system (40 pts), which is a total of 120 pts (20 above the required 100).
