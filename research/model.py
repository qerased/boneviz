"""Iteration 01: finite positive metric trees and planar serial mechanisms.
Python standard library only. Length: metres; angle: radians.
"""
import itertools
import math


def arc_coordinates(points):
    if len(points) < 2:
        raise ValueError('at least two points required')
    lengths = [math.dist(a, b) for a, b in zip(points, points[1:])]
    if any(not math.isfinite(x) or x <= 0 for x in lengths):
        raise ValueError('finite positive segments required')
    total = sum(lengths)
    cumulative = [0.0]
    for length in lengths:
        cumulative.append(cumulative[-1] + length)
    return [s / total for s in cumulative]


def boundary(points, tau, by_index=False):
    """Continuous boundary; linear interpolation of index coordinate if requested."""
    if not 0 <= tau <= 1:
        raise ValueError('tau outside [0,1]')
    u = arc_coordinates(points)
    coordinates = [i / (len(points)-1) for i in range(len(points))] if by_index else u
    for i in range(1, len(points)):
        if tau <= coordinates[i]:
            a = (tau-coordinates[i-1]) / (coordinates[i]-coordinates[i-1])
            return tuple((1-a)*x+a*y for x, y in zip(points[i-1], points[i]))
    return tuple(points[-1])


def suppress_tree(edges, protected=()):
    """Suppress unprotected degree-2 vertices; retain oriented vertex/length provenance.
    Input edges (u,v,length); connected simple tree only, >=1 edge.
    Output paths with endpoints, additive length and original vertex offsets.
    This is a structural view, never deletion of joints from a mechanism.
    """
    adjacency = {}
    for u, v, length in edges:
        if u == v or not math.isfinite(length) or length <= 0:
            raise ValueError('positive lengths and distinct endpoints required')
        if v in adjacency.get(u, {}):
            raise ValueError('parallel edge')
        adjacency.setdefault(u, {})[v] = length
        adjacency.setdefault(v, {})[u] = length
    if not adjacency or len(edges) != len(adjacency)-1:
        raise ValueError('not a tree')
    visited = set()
    stack = [next(iter(adjacency))]
    while stack:
        u = stack.pop()
        if u not in visited:
            visited.add(u)
            stack.extend(adjacency[u])
    if len(visited) != len(adjacency):
        raise ValueError('disconnected')
    if not set(protected) <= set(adjacency):
        raise ValueError('unknown protected vertex')
    anchors = {u for u in adjacency if len(adjacency[u]) != 2} | set(protected)
    used, result = set(), []
    for start in sorted(anchors):
        for nxt in sorted(adjacency[start]):
            if frozenset((start, nxt)) in used:
                continue
            vertices, offsets = [start], [0.0]
            prev, cur = start, nxt
            while True:
                used.add(frozenset((prev, cur)))
                offsets.append(offsets[-1]+adjacency[prev][cur])
                vertices.append(cur)
                if cur in anchors:
                    break
                following = next(v for v in adjacency[cur] if v != prev)
                prev, cur = cur, following
            result.append(dict(start=start, end=cur, length=offsets[-1],
                               vertices=vertices, offsets=offsets))
    return result


def distances(edges):
    """All vertex shortest path distances; Floyd-Warshall reference, tiny graphs only."""
    vertices = sorted({v for u, v, _ in edges} | {u for u, v, _ in edges})
    d = {(u, v): (0.0 if u == v else math.inf) for u in vertices for v in vertices}
    for u, v, w in edges:
        d[u, v] = d[v, u] = w
    for k in vertices:
        for i in vertices:
            for j in vertices:
                d[i, j] = min(d[i, j], d[i, k]+d[k, j])
    return d


def star_correspondences(lengths_a, lengths_b, metric=False, landmark=False):
    """All rooted-star leaf bijections; equal edge lengths if metric=True."""
    if len(lengths_a) != len(lengths_b):
        return []
    return [p for p in itertools.permutations(range(len(lengths_a)))
            if (not landmark or p[0] == 0)
            and (not metric or all(math.isclose(x, lengths_b[p[i]], abs_tol=1e-12)
                                   for i, x in enumerate(lengths_a)))]


def fk(lengths, angles):
    if len(lengths) != len(angles) or not lengths or any(l <= 0 for l in lengths):
        raise ValueError('positive links and matching angles required')
    x = y = theta = 0.0
    for length, angle in zip(lengths, angles):
        theta += angle
        x += length*math.cos(theta)
        y += length*math.sin(theta)
    return (x, y)


def ik2(lengths, target, elbow_limit=math.pi, tol=1e-12):
    """Exact planar 2R position IK, q1 unrestricted, |q2|<=elbow_limit.
    Returns a witness or an analytic radial infeasibility certificate.
    """
    a, b = lengths
    if min(a, b) <= 0 or not 0 <= elbow_limit <= math.pi:
        raise ValueError('invalid lengths or joint limit')
    r = math.hypot(*target)
    inner = math.sqrt(max(0.0, a*a+b*b+2*a*b*math.cos(elbow_limit)))
    outer = a+b
    gap = max(inner-r, r-outer, 0.0)
    if gap > tol:
        return dict(feasible=False, radial_gap_m=gap, angles=None,
                    residual_m=None, inner_m=inner, outer_m=outer)
    c = max(-1.0, min(1.0, (r*r-a*a-b*b)/(2*a*b)))
    q2 = math.acos(c)
    q1 = math.atan2(target[1], target[0])-math.atan2(b*math.sin(q2), a+b*math.cos(q2))
    return dict(feasible=True, radial_gap_m=gap, angles=[q1, q2],
                residual_m=math.dist(fk(lengths, [q1, q2]), target),
                inner_m=inner, outer_m=outer)
