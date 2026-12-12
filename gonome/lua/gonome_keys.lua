-- SPDX-License-Identifier: MIT
-- Input arbitration only. Dictionary, preedit and candidate UI remain Rime/goNom.
local M={}
local function reset(env)
  env.raw=""; env.rendered=""; env.selecting=false; env.expected=nil
end
local function load_aliases()
  local t={}
  local f=io.open(rime_api.get_user_data_dir().."/lua/gonome-vni.tsv","r")
  if not f then return t end
  for line in f:lines() do
    local raw,code=line:match("^([a-z0-9]+)\t([a-z]+)\t")
    if raw then t[raw]=code end
  end
  f:close()
  return t
end
function M.init(env)
  env.aliases=load_aliases()
  env.vni=env.engine.schema.schema_id=="gonome-vni"
  reset(env)
end
local function tail(input)
  return input:match("([A-Za-z]+)$") or ""
end
local function apply_case(code,raw)
  local letters=raw:gsub("[0-9]","")
  if letters:match("^[A-Z]+$") then return code:upper() end
  if letters:match("^[A-Z]") then return code:sub(1,1):upper()..code:sub(2) end
  return code
end
local function replace_tail(ctx,old,new)
  if #old>0 then ctx:pop_input(#old) end
  if #new>0 then ctx:push_input(new) end
end
function M.func(key,env)
  if key:release() or key:ctrl() or key:alt() or key:super() then return 2 end
  local ctx=env.engine.context
  if ctx:get_option("ascii_mode") then reset(env); return 2 end
  local repr=key:repr()
  local input=ctx.input or ""
  if env.expected and input~=env.expected then reset(env) end
  if not ctx:is_composing() then reset(env) end
  if repr=="Escape" or repr=="Return" or repr=="KP_Enter" then reset(env);return 2 end
  if not ctx:is_composing() and not repr:match("^[A-Za-z]$") then return 2 end
  if ctx:is_composing() and ctx.caret_pos~=#input then reset(env);return 2 end
  if repr=="Tab" and env.vni and ctx:has_menu() then
    env.selecting=not env.selecting; return 1
  end
  if repr=="space" and ctx:is_composing() then
    if input:sub(-1)~="'" then ctx:push_input("'") end
    reset(env);return 1
  end
  if not env.vni then return 2 end
  if repr=="BackSpace" and #env.raw>0 then
    local raw=env.raw:sub(1,-2)
    local code=env.aliases[raw:lower()] or raw:gsub("[0-9]","")
    code=apply_case(code,raw)
    replace_tail(ctx,env.rendered,code)
    env.raw=raw;env.rendered=code;env.expected=ctx.input;env.selecting=false
    return 1
  end
  if repr:match("^[1-9]$") and env.selecting then reset(env);return 2 end
  if repr:match("^[A-Za-z]$") or repr:match("^[0-9]$") then
    local isdigit=repr:match("^[0-9]$")~=nil
    if env.raw=="" then env.raw=tail(input);env.rendered=env.raw end
    if isdigit and env.raw=="" then return 2 end
    local raw=env.raw..repr
    if repr=="0" then raw=env.raw:gsub("[1-5]","") end
    local mapped=env.aliases[raw:lower()]
    if not mapped and not isdigit then
      mapped=env.rendered..repr
    elseif not mapped and repr=="0" then
      if raw:match("^[A-Za-z]+$") then mapped=raw end
    end
    if not mapped then reset(env);return 2 end
    local code=apply_case(mapped,raw)
    replace_tail(ctx,env.rendered,code)
    env.raw=raw;env.rendered=code;env.expected=ctx.input;env.selecting=false
    return 1
  end
  reset(env);return 2
end
return M
