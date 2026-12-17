#!/usr/bin/env python3
"""Clang VFS for legacy includes written on case-insensitive Windows/macOS."""
import json, pathlib, sys, subprocess
root = pathlib.Path(sys.argv[1]).resolve()
paths = subprocess.check_output(['git','-C',str(root),'ls-files','-z'],text=True).split('\0')
tree = {}
for rel in paths:
    if not rel: continue
    p = pathlib.PurePosixPath(rel)
    if p.suffix.lower() not in ('.h','.hpp','.inl','.inc','.c','.cc','.cpp','.cxx','.mm','.ipp') and p.name not in ('hash_map','hash_set'): continue
    if not (root/p).is_file(): continue
    node = tree
    for part in p.parts[:-1]: node = node.setdefault(part,{})
    node[p.name] = str(root/p)
def children(node):
    return [{'type':'directory','name':k,'contents':children(v)} if isinstance(v,dict) else {'type':'file','name':k,'external-contents':v} for k,v in sorted(node.items())]
with open(sys.argv[2],'w') as f: json.dump({'version':0,'case-sensitive':False,'roots':[{'type':'directory','name':str(root),'contents':children(tree)}]},f)
