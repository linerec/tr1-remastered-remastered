# Looking at the town

Use the job's Python launcher. Put heavy.sh in front of py.sh for every invocation opening city.trc. Use absolute file names, a separate report directory for each bank and an empty output directory for a fit. Do not write through links to the input bank.

## Survey

```
faces.py BANK REPORT --lod 0 --part 0 64
faces.py BANK REPORT --lod 0 --summarize
faces.py --inspect REPORT/lod0/004.npz --limit 8
faces.py BANK REPORT --lod 1 --surface --part 0 64
faces.py BANK REPORT --lod 1 --surface-counts
faces.py --inspect REPORT/surface1/004.npz
faces.py BANK REPORT --grounds
faces.py BANK REPORT --fittings
faces.py BANK REPORT --outline
faces.py --plant
flicker.py --plant
flicker.py FRAME_FOLDER
```

Finish each pass through 256 tiles. Part ranges are half open. Passes 0 and 1 place fine and middle meshes. Pass 2 selects flat fronts with middle props. Use --assets BANK_WITH_FAR if the survey folder has only a trc. Use --plan ORIGINAL_REPORT/path-plan.npz with --grounds on an inlaid town to recheck the terrain over the original walks. The original and revised reports must have different paths. Reuse an existing report only when resuming the same bank with identical parameters. Use --redo to replace existing tiles. Run --summarize after all parts, once per LOD.

The depth spacing in metres is approximately distance squared times (1/near - 1/far) divided by (2^24 - 1), with the planes converted from town units to metres. The test uses 15 mm as a floor and one depth step at the chosen reach. This is a conservative bound. At 60 m a step is 2.91 mm, at 150 m it is 18.19 mm, and at 300 m it is 72.75 mm. Use --distance to change the default 300 m. A positive result does not prove the faces are simultaneously on screen.

## Reading the results

For placements join owner with places.csv in the matching lod folder. Last owner is the far mesh. Face numbers start at zero in the named mesh at this detail. Material numbers index materials.txt starting at zero. Positions are u and v in blocks and height in metres. Lengths are metres and areas square metres unless otherwise stated.

* pairs in each tile archive holds owner, face, material for each side, projected common area, minimum plane gap, u, v, height, common area within 15 mm. The last area distinguishes the distance-only cases.
* uv holds owner, face, material, u, v, height, area, longest side, UV span, singular value ratio and geometric mean pixels per metre. Medians are over positive density. The samples are ordered by density. Use the corresponding counts.csv and median.npy.
* surface rows hold kind, u, v, height, owner, reference, measure, area. See KINDS in surface_checks.py. Reference is a face for rays and edges, a second owner for support and the WALL index in wall.npy. Minus one means none. A hole gives the cell size. Rays give the distance and hit face area. Support gives separation or penetration and a projected box area. Open edges give length. T candidates give point-to-edge distance. feet.npy uses metres on all three axes.
* outline.csv holds a sampled support displacement and a box area. fittings.csv compares the rear of fittings and shafts to the nearest facade and tests fitted boxes for penetration. paths.csv records projected areas and includes existing terrain pairs at distinct heights. birch.csv counts the packed root collar, with separate columns per detail.
* flicker.py takes raw frames in pairs named qNAMEa.bmp.raw and qNAMEb.bmp.raw with matching BMP or JPG files for size and the review sheet. In the mask red on the marked picture means a local change larger than estimated global light drift. Yellow is also outside both neighbours. Geometry, motion and occlusion all need review.

## Rebuilding

Run laras_home/city/run.py fit_q_faces OLD NEW with city.trc and far together in OLD. Output is only NEW/city.trc. Use this step once on the original bank, keeping the other assets from OLD. It assumes the current town layout and two-unit ground quantization. Existing placement numbers remain stable. The pack step does not change collision, gameplay surfaces, or texture arrays. The separate shader edit also requires rebuilding the DLLs.

