"""Independent Fraction oracle + actual sketch host execution; NOT hardware evidence."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from fractions import Fraction

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('transcript', ROOT/'tools/check_transcript.py')
TRANSCRIPT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TRANSCRIPT)

def costs(src, dst, qa=None, qb=None):
    if not 0 <= src <= 10 or not 0 <= dst <= 10:
        raise ValueError('floor')
    result=[]
    for position, speed, queue in [(0, 2, qa), (10, 1, qb)]:
        if queue is not None and not 0 <= queue <= 10:
            raise ValueError('queue')
        route=[position] + ([] if queue is None else [queue]) + [src, dst]
        result.append(sum((Fraction(abs(a-b),speed) for a,b in zip(route,route[1:])),Fraction(0)) + (0 if queue is None else 2))
    return result

def result_line(rid, src, dst, qa=None, qb=None):
    a,b=costs(src,dst,qa,qb)
    return f'RESULT id={rid} elevator={"A" if a<=b else "B"} etd_a={float(a):.1f} etd_b={float(b):.1f}'

class ReferenceTests(unittest.TestCase):
    def test_model_and_limits(self):
        self.assertEqual(costs(8,2),[7,8]);self.assertEqual(costs(8,2,4),[9,8])
        self.assertEqual(costs(10,0),[10,10])
        for s in range(11):
            for d in range(11):
                for qa in [None,*range(11)]:
                    for qb in [None,*range(11)]:
                        for value in costs(s,d,qa,qb):
                            self.assertEqual((value*2).denominator,1)
                            self.assertLessEqual(value*2,64)
        for s,d in [(-1,2),(11,2),(0,11)]:
            with self.assertRaises(ValueError):costs(s,d)

    def test_transcript_rejects_changes(self):
        # Unit-test data only; never saved as a supposed hardware log.
        text='\n'.join(TRANSCRIPT.EXPECTED)+'\n'
        self.assertTrue(TRANSCRIPT.validate(text)[0])
        for altered in [text.replace('9.0','7.0'),text+'OK RESET\n',text.replace('ERROR code=RANGE\n',''),text.replace('id=3','id=2')]:
            self.assertFalse(TRANSCRIPT.validate(altered)[0])

class FirmwareHostTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler=os.environ.get('UNO_HOST_CXX') or shutil.which('g++')
        if not compiler:raise unittest.SkipTest('No existing g++; independent oracle only, no firmware-host claim')
        cls.directory=tempfile.TemporaryDirectory(prefix='uno-host-')
        cls.exe=Path(cls.directory.name)/('uno-host.exe' if os.name=='nt' else 'uno-host')
        subprocess.run([compiler,'-std=c++11','-Wall','-Wextra','-Werror','-I',str(ROOT/'tests'),str(ROOT/'tests/firmware_harness.cpp'),'-o',str(cls.exe)],check=True,capture_output=True)
    @classmethod
    def tearDownClass(cls):cls.directory.cleanup()
    def run_lines(self,commands):
        done=subprocess.run([str(self.exe)],input=commands,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,check=True,timeout=20)
        return done.stdout.splitlines()
    def test_complete_manual_sequence(self):
        commands='RESET\nREQ 1 8 2\nQUEUE A 4\nSTATE\nREQ 2 8 2\nRESET\nREQ 3 8 2\nREQ 4 11 2\nSTATE\nREQ 5 10 0\nQUEUE A 0\nQUEUE A 10\nSTATE\nCLEAR A\nSTATE\n'
        self.assertEqual(tuple(self.run_lines(commands)),TRANSCRIPT.EXPECTED)
    def test_led_state_and_error_preservation(self):
        for commands,led in [('REQ 1 8 2\nREQ 0 8 2\n','1'),('QUEUE A 4\nREQ 2 8 2\nCLEAR C\n','0'),('REQ 1 8 2\nRESET\n','0')]:
            done=subprocess.run([str(self.exe),'--led'],input=commands,capture_output=True,text=True,check=True)
            self.assertEqual(done.stderr,led)
    def test_all_static_states_and_floors(self):
        commands=[];expected=[TRANSCRIPT.EXPECTED[0]];checks=0
        for qa in [None,*range(11)]:
            for qb in [None,*range(11)]:
                commands.extend(['RESET', 'CLEAR A' if qa is None else f'QUEUE A {qa}', 'CLEAR B' if qb is None else f'QUEUE B {qb}'])
                expected.extend(['OK RESET','OK CLEAR elevator=A' if qa is None else f'OK QUEUE elevator=A floor={qa}','OK CLEAR elevator=B' if qb is None else f'OK QUEUE elevator=B floor={qb}'])
                for s in range(11):
                    for d in range(11):
                        commands.append(f'REQ 65535 {s} {d}');expected.append(result_line(65535,s,d,qa,qb));checks+=1
        self.assertEqual(self.run_lines('\n'.join(commands)+'\n'),expected)
        print(f'Compared {checks} actual host-sketch decisions with independent exact Fraction oracle; no hardware evidence')
    def test_parser_errors_preserve_state_and_recover(self):
        invalid=[('', 'EMPTY'),('WHAT','SYNTAX'),('RESET extra','SYNTAX'),('REQ 1 2','SYNTAX'),('REQ 1 2 3 x','SYNTAX'),('REQ x 2 3','NUMBER'),('REQ 65536 2 3','NUMBER'),('REQ 0 2 3','ID'),('REQ -1 2 3','NUMBER'),('REQ 1 11 3','RANGE'),('QUEUE C 4','ELEVATOR'),('QUEUE A 11','RANGE'),('QUEUE A 99999999999999999','NUMBER'),('CLEAR AA','ELEVATOR'),('REQ 1 2 3 4 5','SYNTAX'),('X'*64,'LINE_LONG'),('X'*200,'LINE_LONG'),('RE\x00SET','CHARACTER'),('RE\rSET','CHARACTER'),('RE\x7fSET','CHARACTER')]
        for command,error in invalid:
            with self.subTest(command=repr(command)):
                rows=self.run_lines('QUEUE A 4\nSTATE\n'+command+'\nSTATE\nREQ 2 8 2\n')
                self.assertEqual(rows[3],f'ERROR code={error}');self.assertEqual(rows[2],rows[4]);self.assertEqual(rows[5],result_line(2,8,2,4))
        self.assertEqual(self.run_lines(' '*63+'\n')[-1],'ERROR code=EMPTY')
        self.assertEqual(self.run_lines(' '*63+'\r\n')[-1],'ERROR code=EMPTY')
        self.assertEqual(self.run_lines('RESET\r\nREQ\t0001 8 2\r\n')[-1],result_line(1,8,2))
        self.assertEqual(len(self.run_lines('RESET')),1) # no LF, no response

if __name__=='__main__':unittest.main(verbosity=2)
