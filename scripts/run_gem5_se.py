import argparse, m5
from m5.objects import *

parser = argparse.ArgumentParser()
parser.add_argument("--cpu", choices=["atomic", "timing", "o3"], required=True)
parser.add_argument("--binary", required=True)
args = parser.parse_args()

system = System()
system.clk_domain = SrcClockDomain(clock="2GHz", voltage_domain=VoltageDomain())
system.mem_mode = "atomic" if args.cpu == "atomic" else "timing"
system.mem_ranges = [AddrRange("512MB")]

if args.cpu == "atomic":
    system.cpu = ArmAtomicSimpleCPU()
elif args.cpu == "timing":
    system.cpu = ArmTimingSimpleCPU()
else:
    system.cpu = ArmO3CPU()
    system.cpu.fetchWidth = 4
    system.cpu.decodeWidth = 4
    system.cpu.renameWidth = 4
    system.cpu.issueWidth = 4
    system.cpu.dispatchWidth = 4
    system.cpu.wbWidth = 4
    system.cpu.commitWidth = 4
    system.cpu.numROBEntries = 32
    system.cpu.numIQEntries = 16
    system.cpu.LQEntries = 16
    system.cpu.SQEntries = 16

system.membus = SystemXBar()
if args.cpu == "o3":
    class L1I(Cache):
        size = "32kB"; assoc = 4; tag_latency = 2; data_latency = 2; response_latency = 2; mshrs = 4; tgts_per_mshr = 8
    class L1D(Cache):
        size = "32kB"; assoc = 4; tag_latency = 2; data_latency = 2; response_latency = 2; mshrs = 4; tgts_per_mshr = 8
    system.cpu.icache = L1I()
    system.cpu.dcache = L1D()
    system.cpu.icache.cpu_side = system.cpu.icache_port
    system.cpu.dcache.cpu_side = system.cpu.dcache_port
    system.cpu.icache.mem_side = system.membus.cpu_side_ports
    system.cpu.dcache.mem_side = system.membus.cpu_side_ports
else:
    system.cpu.icache_port = system.membus.cpu_side_ports
    system.cpu.dcache_port = system.membus.cpu_side_ports

system.cpu.createInterruptController()
system.mem_ctrl = MemCtrl()
system.mem_ctrl.dram = DDR3_1600_8x8(range=system.mem_ranges[0])
system.mem_ctrl.port = system.membus.mem_side_ports
system.system_port = system.membus.cpu_side_ports

system.workload = SEWorkload.init_compatible(args.binary)
proc = Process()
proc.cmd = [args.binary]
system.cpu.workload = proc
system.cpu.createThreads()

root = Root(full_system=False, system=system)
m5.instantiate()
ev = m5.simulate()
print(f"GEM5_DONE cpu={args.cpu} bin={args.binary} tick={m5.curTick()} cause={ev.getCause()}")
