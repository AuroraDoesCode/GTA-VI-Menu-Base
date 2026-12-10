-- Run using tools/test_bootstraps.py against a local Lua 5.4 library.
-- Both bootstraps are loaded by the runner before this test chunk.
assert(g_globals.count()==0 and g_locals.count()==0)
local doc={edition='enhanced',build='fixture',source='test',entries={{name='Alpha',type='int',description='Test counter'},{name='Beta',type='bool'}}}
assert(g_globals.load_reference(doc)==2)
assert(g_globals.source().matches_edition and not g_globals.source().live)
doc.entries[1].name='Modified'
local a=g_globals.find('Alpha');assert(a and a.type=='int');a.type='mutated';assert(g_globals.find('Alpha').type=='int')
local rows,total=g_globals.list(1,1);assert(#rows==1 and total==2 and rows[1].name=='Beta')
rows,total=g_globals.search('COUNTER');assert(#rows==1 and total==1 and rows[1].name=='Alpha')
assert(not pcall(g_globals.load_reference,{edition='legacy',build='fixture',source='test',entries={{name='A',type='int'},{name='A',type='int'}}}))
assert(g_globals.count()==2 and g_globals.source().edition=='enhanced')
assert(not pcall(g_globals.list,0,65))
assert(not pcall(g_globals.list,-1))
assert(g_locals.load_reference({edition='legacy',build='fixture',source='test',entries={{script='one',name='value',type='int'},{script='two',name='value',type='bool'}}})==2)
assert(not g_locals.source().matches_edition)
assert(g_locals.find('value','one').type=='int' and g_locals.find('value','two').type=='bool')
rows,total=g_locals.list(0,32,'two');assert(#rows==1 and total==1 and rows[1].script=='two')
assert(not pcall(g_locals.find,'value'))
g_globals.clear();assert(g_globals.count()==0 and g_locals.count()==2)
local root=menu.my_root()
local branch=root:list('branch');local child=branch:label('child')
assert(branch:remove() and not branch:is_valid() and not child:is_valid() and not child:remove())
assert(not pcall(child.get,child))
assert(not pcall(root.remove,root))
for i=1,200 do local x=root:label('temporary');assert(x:remove()) end
local labels={}
for i=1,64 do labels[i]=root:label('entry') end
assert(not pcall(root.label,root,'overflow'))
for _,v in ipairs(labels) do assert(v:remove()) end
local victim
root:action('remove',function() victim:remove() end)
victim=root:label('victim')
root:label('survivor')
mock_render()
assert(not victim:is_valid())
assert(mock_seen.survivor and not mock_seen.victim)
