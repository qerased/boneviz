"""Run from any directory: python3 -B /path/to/research/run_experiments.py."""
import csv
import hashlib
import json
import math
from pathlib import Path
import platform
import random
import sys
from model import arc_coordinates, boundary, distances, fk, ik2, star_correspondences, suppress_tree

HERE = Path(__file__).resolve().parent


def run(config):
    rng = random.Random(config['seed'])
    tau = config['boundary_tau']
    base = [(0., 0., 0.), (.5, 0., 0.), (1., 0., 0.)]
    subdivisions = []
    for trial in range(config['subdivision_trials']):
        # Preserve old point x=.5; insert only into distal half.
        xs = [0., .5] + sorted(.5+.5*rng.random() for _ in range(1+trial % 16)) + [1.]
        points = [(x, 0., 0.) for x in xs]
        u = arc_coordinates(points)
        middle = xs.index(.5)
        subdivisions.append(dict(trial=trial, points=points, vertex_count=len(xs),
            old_point_index_u=middle/(len(xs)-1), old_point_arc_u=u[middle],
            index_boundary_x=boundary(points, tau, True)[0],
            arc_boundary_x=boundary(points, tau)[0],
            index_drift_m=abs(boundary(points, tau, True)[0]-boundary(base, tau, True)[0]),
            arc_drift_m=abs(boundary(points, tau)[0]-tau)))
    # Explicit common-point label flip, not just interpolated boundary drift.
    counterexample = dict(base_x=[0., .8, 1.], refined_x=[0., .2, .4, .6, .8, 1.],
                         landmark_x=.8, index_u_before=.5, index_u_after=.8,
                         arc_u_before=.8, arc_u_after=.8, tau=tau)
    points = [(0., 0., 0.), (.4, .3, .1), (1., .3, .7), (1.2, .8, 1.)]
    reference_u = arc_coordinates(points)
    reference_b = boundary(points, tau)
    invariance = []
    for trial in range(config['invariance_trials']):
        axis = [rng.uniform(-1, 1) for _ in range(3)]
        norm = math.sqrt(sum(x*x for x in axis))
        axis = [x/norm for x in axis]
        angle = rng.uniform(-math.pi, math.pi)
        c, s = math.cos(angle), math.sin(angle)
        scale = 10**rng.uniform(*config['scale_range_log10'])
        translation = [rng.uniform(-5, 5) for _ in range(3)]
        def transform(p):
            dot = sum(a*b for a, b in zip(axis, p))
            cross = (axis[1]*p[2]-axis[2]*p[1], axis[2]*p[0]-axis[0]*p[2], axis[0]*p[1]-axis[1]*p[0])
            return tuple(scale*(c*p[i]+s*cross[i]+(1-c)*dot*axis[i])+translation[i] for i in range(3))
        moved = list(map(transform, points))
        invariance.append(dict(trial=trial, axis=axis, angle_rad=angle, scale=scale,
            translation_m=translation, transformed_points=moved,
            arc_u_error=max(abs(a-b) for a,b in zip(reference_u, arc_coordinates(moved))),
            boundary_equivariance_error=math.dist(boundary(moved,tau),transform(reference_b))/scale))
    edges = [(0,1,.4),(1,2,.6),(2,3,.8),(2,4,1.2)]
    reduced = suppress_tree(edges, protected=[0])
    reduced_edges = [(e['start'],e['end'],e['length']) for e in reduced]
    original_d, reduced_d = distances(edges), distances(reduced_edges)
    suppression = dict(edges=edges, reduced=reduced,
        retained_distance_errors=[dict(pair=list(k), error=abs(v-original_d[k])) for k,v in reduced_d.items()],
        bent_chain_points=[[0,0],[1,0],[1,1]], arc_length_m=2., chord_length_m=math.sqrt(2),
        articulated_endpoint=fk([1,1],[0,math.pi/2]),
        rigid_replacement_min_endpoint_error_m=2-math.sqrt(2))
    # A three-level deterministic hierarchy, retaining every original path.
    hierarchy_edges=[(0,1,.2),(1,2,.3),(2,3,.5),(3,4,.8),(3,5,1.2)]
    hierarchy=[]
    for anchors in ([0,1,2,3,4,5],[0,2],[0]):
        paths=suppress_tree(hierarchy_edges,anchors)
        ds=distances([(e['start'],e['end'],e['length']) for e in paths])
        original=distances(hierarchy_edges)
        hierarchy.append(dict(protected=anchors,paths=paths,edge_count=len(paths),
            max_distance_error=max(abs(value-original[pair]) for pair,value in ds.items())))
    contact_solution=ik2([1,1],(1,-1))
    suppression['contact_counterexample']=dict(base_m=[0,1],fixed_contact_m=[1,0],
        original_dof=2,replacement_dof=1,original_angles=contact_solution['angles'],
        original_contact_error_m=contact_solution['residual_m'],
        replacement_min_contact_error_m=2-math.sqrt(2),
        constraint='fixed base and anchored no-slip endpoint, not merely y=0')
    suppression['hierarchy']=hierarchy
    ambiguity = []
    for name, a, b, metric, landmark in [
        ('equal_topology',[1,1],[1,1],False,False),
        ('equal_metric',[1,1],[1,1],True,False),
        ('unequal_topology',[1,2],[2,1],False,False),
        ('unequal_metric',[1,2],[2,1],True,False),
        ('equal_with_landmark',[1,1],[1,1],True,True),
        ('two_to_four',[1,1],[1,1,1,1],False,False)]:
        maps=star_correspondences(a,b,metric,landmark)
        ambiguity.append(dict(case=name, source_lengths=a, target_lengths=b,
            use_metric=metric, use_landmark=landmark, maps=maps, count=len(maps)))
    ik_rows=[]
    for frame in range(config['ik_frames']):
        t=frame/(config['ik_frames']-1)
        radius=.3+1.6*(.5-.5*math.cos(2*math.pi*t))
        theta=-.6+1.2*t
        goal=(radius*math.cos(theta), radius*math.sin(theta))
        source=ik2(config['source_lengths_m'],goal)
        for target in config['targets']:
            lengths=target['lengths_m']
            effective=[lengths[0],sum(lengths[1:])]
            solved=ik2(effective,goal,target['elbow_limit_rad'])
            angles=solved['angles']
            if angles and len(lengths)==3:
                angles=angles+[0.0]
            witness=fk(lengths,angles) if angles else None
            copied=source['angles'] + ([0.] if len(lengths)==3 else [])
            ik_rows.append(dict(frame=frame,time_s=t,target=target['name'],goal=goal,
                source_angles=source['angles'],source_residual_m=source['residual_m'],
                target_lengths_m=lengths, target_angles=angles, endpoint=witness,
                copy_angle_error_m=math.dist(fk(lengths,copied),goal),
                copy_joint_limit_violation_rad=max(0.0,abs(copied[1])-target['elbow_limit_rad']), **{k:v for k,v in solved.items() if k!='angles'}))
    summary=dict(subdivision_max_index_drift_m=max(x['index_drift_m'] for x in subdivisions),
        subdivision_max_arc_drift_m=max(x['arc_drift_m'] for x in subdivisions),
        max_arc_u_error=max(x['arc_u_error'] for x in invariance),
        max_boundary_equivariance_error=max(x['boundary_equivariance_error'] for x in invariance),
        max_retained_distance_error=max(x['error'] for x in suppression['retained_distance_errors']),
        correspondence_counts={r['case']:r['count'] for r in ambiguity}, ik={})
    for target in config['targets']:
        rows=[r for r in ik_rows if r['target']==target['name']]
        feasible=[r for r in rows if r['feasible']]
        summary['ik'][target['name']]=dict(feasible=len(feasible),total=len(rows),
            max_feasible_residual_m=max((r['residual_m'] for r in feasible),default=None),
            mean_copy_error_m=sum(r['copy_angle_error_m'] for r in rows)/len(rows),
            copy_joint_limit_violations=sum(r['copy_joint_limit_violation_rad']>config['numeric_tolerance'] for r in rows))
    return dict(config=config, subdivisions=subdivisions, boundary_counterexample=counterexample,
                invariance=invariance, suppression=suppression, ambiguity=ambiguity, ik=ik_rows, summary=summary)


def main():
    config=json.loads((HERE/'config.json').read_text())
    result=run(config)
    out=HERE/'results'
    out.mkdir(exist_ok=True)
    (out/'raw.json').write_text(json.dumps(result,indent=2,sort_keys=True,allow_nan=False)+'\n')
    for key in ('subdivisions','invariance','ambiguity','ik'):
        rows=result[key]
        with (out/(key+'.csv')).open('w',newline='') as f:
            writer=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
            writer.writeheader()
            writer.writerows({k:json.dumps(v) if isinstance(v,(list,tuple,dict)) else v for k,v in row.items()} for row in rows)
    (out/'summary.json').write_text(json.dumps(result['summary'],indent=2,sort_keys=True)+'\n')
    files=['model.py','run_experiments.py','test_model.py','config.json']
    manifest=dict(python=sys.version,platform=platform.platform(),seed=config['seed'],
        command='python3 -B boneviz/research/run_experiments.py',
        sha256={name:hashlib.sha256((HERE/name).read_bytes()).hexdigest() for name in files},
        raw_sha256=hashlib.sha256((out/'raw.json').read_bytes()).hexdigest())
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2,sort_keys=True)+'\n')
    print(json.dumps(result['summary'],indent=2,sort_keys=True))


if __name__=='__main__':
    main()
