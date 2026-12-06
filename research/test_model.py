import json
import math
from pathlib import Path
import unittest
from model import arc_coordinates, boundary, distances, fk, ik2, star_correspondences, suppress_tree
from run_experiments import run


class ModelTests(unittest.TestCase):
    def test_exact_boundary_and_existing_vertex_flip(self):
        a=[(0,0),(.8,0),(1,0)]
        b=[(0,0),(.2,0),(.4,0),(.6,0),(.8,0),(1,0)]
        self.assertLess(1/2,.72)
        self.assertGreater(4/5,.72)
        self.assertAlmostEqual(arc_coordinates(a)[1],arc_coordinates(b)[4])
        for p in (a,b):
            self.assertAlmostEqual(boundary(p,.72)[0],.72)
        self.assertNotAlmostEqual(boundary(a,.72,True)[0],boundary(b,.72,True)[0])

    def test_boundary_endpoints_and_bent_path(self):
        p=[(0,0),(1,0),(1,1)]
        self.assertEqual(boundary(p,0),(0,0))
        self.assertEqual(boundary(p,1),(1,1))
        self.assertEqual(boundary(p,.75),(1,.5))

    def test_degenerate_geometry_rejected(self):
        for p in ([(0,0)],[(0,0),(0,0)],[(0,0),(math.nan,0)]):
            with self.assertRaises(ValueError):
                arc_coordinates(p)
        with self.assertRaises(ValueError):
            boundary([(0,0),(1,0)],1.1)

    def test_suppression_provenance_and_protected_joint(self):
        edges=[(0,1,.4),(1,2,.6),(2,3,2),(2,4,3)]
        reduced=suppress_tree(edges,[0])
        path=next(e for e in reduced if e['start']==0)
        self.assertEqual(path['vertices'],[0,1,2])
        self.assertEqual(path['offsets'],[0,.4,1])
        before=distances(edges)
        after=distances([(e['start'],e['end'],e['length']) for e in reduced])
        for pair,value in after.items():
            self.assertAlmostEqual(value,before[pair])
        self.assertEqual(len(suppress_tree(edges,[0,1])),4)

    def test_invalid_graphs_rejected(self):
        cases=[[],[(0,0,1)],[(0,1,0)],[(0,1,1),(0,1,2)],
               [(0,1,1),(1,2,1),(2,0,1)],
               [(0,1,1),(1,2,1),(2,0,1),(3,4,1)]]
        for edges in cases:
            with self.assertRaises(ValueError):
                suppress_tree(edges)

    def test_correspondence_requires_information(self):
        self.assertEqual(len(star_correspondences([1,1],[1,1],True)),2)
        self.assertEqual(star_correspondences([1,2],[2,1],True),[(1,0)])
        self.assertEqual(len(star_correspondences([1,1],[1,1],True,True)),1)
        self.assertEqual(star_correspondences([1,1],[1,1,1,1]),[])

    def test_joint_suppression_is_not_kinematic_equivalence(self):
        tip=fk([1,1],[0,math.pi/2])
        self.assertAlmostEqual(math.hypot(*tip),math.sqrt(2))
        # Any single rigid link of length 2 has radius 2, regardless of orientation.
        self.assertGreater(2-math.hypot(*tip),.58)

    def test_ik_known_solutions_and_boundaries(self):
        for goal in [(0,0),(1,1),(2,0),(-1,1)]:
            result=ik2([1,1],goal)
            self.assertTrue(result['feasible'])
            self.assertLess(math.dist(fk([1,1],result['angles']),goal),1e-10)
        self.assertTrue(ik2([1.6,.4],(1.2,0))['feasible'])
        self.assertFalse(ik2([1.6,.4],(1.19,0))['feasible'])
        self.assertFalse(ik2([1,1],(2.01,0))['feasible'])
        self.assertFalse(ik2([1,1],(1,0),math.pi/2)['feasible'])

    def test_three_link_witness(self):
        result=ik2([.7,.9],(1,.5))
        self.assertTrue(result['feasible'])
        self.assertLess(math.dist(fk([.7,.5,.4],result['angles']+[0]),(1,.5)),1e-10)

    def test_hierarchy_and_contact_counterexample(self):
        config=json.loads((Path(__file__).parent/'config.json').read_text())
        data=run(config)['suppression']
        self.assertEqual([x['edge_count'] for x in data['hierarchy']],[5,4,3])
        for level in data['hierarchy']:
            self.assertLess(level['max_distance_error'],1e-10)
        contact=data['contact_counterexample']
        self.assertLess(contact['original_contact_error_m'],1e-10)
        self.assertGreater(contact['replacement_min_contact_error_m'],.58)

    def test_seeded_experiment_properties(self):
        config=json.loads((Path(__file__).parent/'config.json').read_text())
        data=run(config)
        self.assertEqual(data,run(config))
        tol=config['numeric_tolerance']
        for key in ('subdivision_max_arc_drift_m','max_arc_u_error',
                    'max_boundary_equivariance_error','max_retained_distance_error'):
            self.assertLessEqual(data['summary'][key],tol)
        self.assertGreater(data['summary']['subdivision_max_index_drift_m'],.1)
        for row in data['ik']:
            self.assertLess(row['source_residual_m'],tol)
            if row['feasible']:
                self.assertLess(math.dist(row['endpoint'],row['goal']),tol)
            else:
                self.assertGreater(row['radial_gap_m'],0)


if __name__=='__main__':
    unittest.main(verbosity=2)
