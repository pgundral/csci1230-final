## Project 2: Intersect

Please fill this out for Intersect only. The project handout can be found [here](https://cs1230.graphics/projects/ray/1).

### Output Comparison

Run the program with the specified `.ini` file to compare your output (it should automatically save to the correct path).

> If your program can't find certain files or you aren't seeing your output images appear, make sure to:<br/>
>
> 1. Set your working directory to the project directory
> 2. Set the command-line argument in Qt Creator to `template_inis/intersect/<ini_file_name>.ini`
> 3. Clone the `scenefiles` submodule. If you forgot to do this when initially cloning this repository, run `git submodule update --init --recursive` in the project directory

> Note: once all images are filled in, the images will be the same size in the expected and student outputs.

| File/Method To Produce Output |                                                           Expected Output                                                            |                                                             Your Output                                                              |
| :---------------------------: | :----------------------------------------------------------------------------------------------------------------------------------: | :----------------------------------------------------------------------------------------------------------------------------------: |
|         unit_cone.ini         |      ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cone.png)       |        ![Place unit_cone.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cone.png)         |
|       unit_cone_cap.ini       |    ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cone_cap.png)     |    ![Place unit_cone_cap.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cone_cap.png)     |
|       unit_cone_top.ini       |    ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cone_top.png)     |    ![Place unit_cone_top.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cone_top.png)     |
|         unit_cube.ini         |      ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cube.png)       |        ![Place unit_cube.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cube.png)         |
|       unit_cylinder.ini       |    ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cylinder.png)     |    ![Place unit_cylinder.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cylinder.png)     |
|   unit_cylinder_bottom.ini    | ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_cylinder_bottom.png) | ![Place unit_cylinder.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_cylinder_bottom.png) |
|        unit_sphere.ini        |     ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_sphere.png)      |      ![Place unit_sphere.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_sphere.png)       |
|        unit_sphere_inside.ini        |     ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/unit_sphere_inside.png)      |      ![Place unit_sphere_inside.png in student_outputs/intersect/required folder](student_outputs/intersect/required/unit_sphere_inside.png)       |
|       parse_matrix.ini        |     ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/parse_matrix.png)     |     ![Place parse_matrix.png in student_outputs/intersect/required folder](student_outputs/intersect/required/parse_matrix.png)      |
|           normal_total.ini           |     ![](https://raw.githubusercontent.com/BrownCSCI1230/scenefiles/main/intersect/required_outputs/normal_total.png)     |         ![Place normal_total.png in student_outputs/intersect/required folder](student_outputs/intersect/required/total.png)         |



### Design Choices

The following definitions/structures were added to `utils/scenedata.h`
* Enum `CoordinateSpace` helps track the three coordinate spaces for each object (camera, world, object)
* Struct `PreparedShape` prepares a `ScenePrimitive` with all of the relevant transformation matrices so you only have to calculate them once
    * This happens in the constructor for `RayTraceScene`

The basic structure of the code uses the following three classes:

#### `Camera` (given)
* Stores the position, height/aspectRatio, and relevant transformation matrices (viewMatrix and cameraToWorld)
* Contains a helper which _applies_ the cameraToWorld matrix to a given Ray and transforms it to `WORLD_SPACE`
#### `Ray` (in `ray.h`/`ray.cpp`):
* Describes a ray and contains the following basic information:
    - Coordinate space
    - Origin (the point P)
    - Direction (the direction vector d)
* A `Ray` object generates `Intersection` objects by calling the various member functions to do an intersection test (in Object Space)
#### `Intersection` (in `intersection.h`/`intersection.cpp`)
* Describes a given intersection with a primitive, containing the following info:
    - Coordinate space
    - Parameter t ("distance" along the ray)
    - Position/coordinates
    - A pointer to the object that generated the intersection
    - A normal vector
    - (Optional) Stored information about the given Cube Face or Cap that generated the intersection
* An `Intersection` object uses the stored information to calculate it's normal vector in Object Space
* It can then transform the normal to World Space and output it for the renderer

#### The main render loop `RayTracer::render`

This is the main function that implements the ray tracing algorithm as discussed in class.

<details>
<summary>Recap/summary of algo</summary>

As a recap, we

* Loop over the pixels
* Calculate relative view plane coordinates `viewX` and `viewY`
    - __NOTE:__ I negated the calculation for the view plane Y from the index j presented in class, since we start in the top left corner
* Transform into true (u,v,k) coordinates using the view plane dimensions
* Generate a `Ray` from Camera Space
* Transform to World Space
* For each object in the scene, transform the `Ray` to Object Space and calculate an `Intersection` 
* Keep the closest `Intersection` to the camera

To color the pixel, we

* Calculate the surface normal in Object Space
* Transform the normal to World Space (using the special matrix discussed in class)
* Normalize the normal vector so it's length 1
* Apply our lighting model (in this case just `(normal + 1) / 2`)

</details>

### Collaboration/References

### Known Bugs

### Extra Credit
