# Skeleton Labeling Algorithms

Each algorithm is independent from rendering. It receives a `Skeleton` and returns a
`SkeletonLabeling`, where `categories[joint.id]` is the category for that joint.

To add an algorithm:

1. Create `algorithms/MyAlgorithm.h` and `algorithms/MyAlgorithm.cpp`.
2. Inherit from `SkeletonLabelingAlgorithm`.
3. Implement `id()`, `name()`, and `label(const Skeleton& skeleton)`.
4. Add the header include and `std::make_unique<MyAlgorithm>()` call in
   `SkeletonLabelingRegistry.cpp`.
5. Add the new `.h` and `.cpp` files to `CMakeLists.txt`.

The algorithm does not know about 3D, planar view, tables, or colors. Those layers
only consume the returned `SkeletonLabeling`.
