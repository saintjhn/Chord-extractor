import sys
import numpy as np,onnxruntime as rt
x=np.zeros((1,43844,1),np.float32)
x[0,5632:,0]=.25*np.sin(2*np.pi*440*np.arange(43844-5632)/22050)
s=rt.InferenceSession(sys.argv[1],providers=['CPUExecutionProvider'])
y=s.run(['StatefulPartitionedCall:1'], {'serving_default_input_2:0':x})[0].flatten()
for d in sys.argv[2:]:
 a=np.fromfile(d+'/activation.bin',np.float32)
 print(d,len(y),np.max(abs(a-y)),np.sum((a>=.3)!=(y>=.3)))
 assert np.max(abs(a-y)) < 1e-4 and not np.any((a>=.3)!=(y>=.3))
