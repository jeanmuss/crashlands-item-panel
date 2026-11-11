param([int]$GameProcessId,[switch]$EnableToggle)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$runtime=Join-Path $root 'work/runtime'
$ini=Join-Path $runtime 'CrashlandsPanel.ini'
$request=Join-Path $runtime "panel-$GameProcessId.req"
$receipt=Join-Path $runtime "panel-$GameProcessId.result"
$rows=@() # Native natural-source catalogue is populated on refresh.
$nativeText=@{}
foreach($language in @('en','zh-cn')){
 $nativeText[$language]=(Get-Content -Raw -Encoding UTF8 (Join-Path $root "work/runtime/ui_text_$language.json")|ConvertFrom-Json).tags
}
$script:eligible=@()
$script:hasSnapshot=$false
$form=New-Object Windows.Forms.Form
$form.Text='Crashlands'
$form.Font=New-Object Drawing.Font('Microsoft YaHei UI',10)
$form.ClientSize=New-Object Drawing.Size(860,590)
$form.FormBorderStyle='FixedDialog'
$form.MaximizeBox=$false
$form.BackColor=[Drawing.ColorTranslator]::FromHtml('#292238')
$form.ForeColor=[Drawing.Color]::White
$script:lang='zh'
$script:page=1
$script:lastPage=1
$script:pending=0
$script:locked=$false
$script:rebuilding=$false
$script:images=@()
$tip=New-Object Windows.Forms.ToolTip
$tip.AutoPopDelay=12000
function Control($type,$x,$y,$w,$h){
 $c=New-Object "Windows.Forms.$type"
 $c.ForeColor=$form.ForeColor
 if($type -in 'Button','TextBox','ListBox','NumericUpDown'){
  $c.BackColor=[Drawing.ColorTranslator]::FromHtml('#40354F')
 }
 if($type -eq 'Button'){
  $c.FlatStyle='Flat'
  $c.FlatAppearance.BorderColor=[Drawing.Color]::FromArgb(160,90,209)
  $c.FlatAppearance.MouseOverBackColor=[Drawing.ColorTranslator]::FromHtml('#574465')
  $c.FlatAppearance.MouseDownBackColor=[Drawing.ColorTranslator]::FromHtml('#30283B')
 }
 $c.SetBounds($x,$y,$w,$h)
 $form.Controls.Add($c)
 return $c
}
function L($zh,$en){if($script:lang -eq 'zh'){$zh}else{$en}}
$categories=Control TreeView 10 52 144 460
$categories.BackColor=[Drawing.ColorTranslator]::FromHtml("#40354F")
$categories.HideSelection=$false
$search=Control TextBox 165 13 245 30
$speedLabel=Control Label 423 15 85 28
$setting=100
if(Test-Path $ini){$v=Select-String -Path $ini -Pattern '^SpeedPercent=(100|200|400)$';if($v){$setting=[int]$v.Matches[0].Groups[1].Value}}
$x=506
foreach($n in 100,200,400){
 $b=Control RadioButton $x 10 63 30
 $b.Text=('{0:F1}×' -f ($n/100));$b.Tag=$n;$b.Checked=$n -eq $setting
 $b.Add_CheckedChanged({if($this.Checked){
  $tmp="$ini.tmp";[IO.File]::WriteAllLines($tmp,@('[Player]',"SpeedPercent=$($this.Tag)"),[Text.Encoding]::ASCII)
  if([IO.File]::Exists($ini)){[IO.File]::Replace($tmp,$ini,"$ini.previous")}else{[IO.File]::Move($tmp,$ini)}
 }})
 $x+=67
}
$langButton=Control Button 725 9 120 32
$searchLabel=Control Label 12 16 140 28
$prev=Control Button 165 513 48 30
$next=Control Button 218 513 48 30
$prev.Text='◀';$next.Text='▶'
$pageBox=Control NumericUpDown 281 515 72 30
$pageBox.Minimum=1
$pageInfo=Control Label 365 518 145 28
$hint=Control Label 516 518 334 34
$status=Control Label 12 554 834 30
$refresh=Control Button 10 513 144 30
$refresh.Text='刷新图鉴'
$refresh.Add_Click({
 $script:eligible=@()
 $script:hasSnapshot=$false
 Render
 Request-Item ([pscustomobject]@{id=-1;zh='图鉴';en='Compendium'}) 0
})
$tiles=@()
function Request-Item($row,$count){
 if($script:locked -or $script:pending){return}
 if($row.id -ge 0 -and !$script:hasSnapshot){$status.Text=L '请先点击刷新图鉴' 'Refresh the compendium first';return}
 if($row.id -notin @(-1,-2) -and $row.id -notin $eligible){$status.Text=L '该物品尚未解锁，或仅供查看' 'Locked or preview only';return}
 if(Test-Path $request){return}
 $tick=[Environment]::TickCount -band [long]4294967295
 $token=Get-Random -Minimum 1 -Maximum 2147483647
 $tmp="$request.$token.tmp"
 [IO.File]::WriteAllText($tmp,"$token $tick $($row.id) $count",[Text.Encoding]::ASCII)
 [IO.File]::Move($tmp,$request)
 $script:pending=$token
 $script:requestedAt=[DateTime]::UtcNow
 $script:lastItem=$row.($script:lang)
 $script:lastCount=$count
 $status.Text=L '等待游戏处理…' 'Waiting for game…'
}
for($i=0;$i -lt 20;$i++){
 $tile=Control Button (165+137*($i%5)) (52+114*[math]::Floor($i/5)) 130 108
 $tile.TextImageRelation='ImageAboveText'
 $tile.TextAlign='MiddleCenter';$tile.ImageAlign='MiddleCenter'
 $tile.AutoEllipsis=$true
 $tile.Add_MouseUp({param($sender,$e)
  if(!$sender.Tag){return}
  if($e.Button -eq 'Left'){Request-Item $sender.Tag 1}
  if($e.Button -eq 'Right'){Request-Item $sender.Tag 10}
 })
 $tiles+=$tile
}
function Render {
 if($script:rebuilding){return}
 $script:rebuilding=$true
 try {
  $selection=$categories.SelectedNode.Tag
  $world=if($selection){$selection.world}else{1}
  $cat=if($selection){$selection.category}else{-1}
  $q=$search.Text.Trim()
  $filtered=@($rows | Where-Object {
    (($_.worlds -band $world) -ne 0) -and ($cat -ne -2 -or $_.id -in $eligible) -and ($cat -ne -3 -or $_.fish) -and ($cat -lt 0 -or $_.type -eq $cat) -and (!$q -or "$($_.zh) $($_.en)".IndexOf($q,[StringComparison]::OrdinalIgnoreCase) -ge 0 -or "$($_.id)" -eq $q)
  })
  $script:lastPage=[Math]::Max(1,[int][Math]::Ceiling($filtered.Count/20))
  $script:page=[Math]::Min($script:lastPage,$script:page)
  $pageBox.Maximum=$script:lastPage;$pageBox.Value=$script:page
  $pageInfo.Text="$($script:page) / $($script:lastPage)"
  $prev.Enabled=$script:page -gt 1;$next.Enabled=$script:page -lt $script:lastPage
  foreach($tile in $tiles){$tile.Image=$null}
  foreach($image in $script:images){$image.Dispose()};$script:images=@()
  for($i=0;$i -lt 20;$i++){
   $tile=$tiles[$i];$index=20*($script:page-1)+$i
   $tile.Visible=$index -lt $filtered.Count
   if($index -ge $filtered.Count){$tile.Tag=$null;continue}
   $row=$filtered[$index];$tile.Tag=$row
   $name=$row.($script:lang)
   if(!$name){$name="$($row.id)"}
   if($row.type -eq 38){$name="! $name"}
   $tile.Text=$name
   $png=Join-Path $root "work/sprites/$($row.sprite).png"
   if(Test-Path -LiteralPath $png){
    $src=[Drawing.Image]::FromFile($png)
    try{
     $scale=[Math]::Min(85/$src.Width,62/$src.Height)
     $image=New-Object Drawing.Bitmap($src,[Drawing.Size]::new([Math]::Max(1,[int]($src.Width*$scale)),[Math]::Max(1,[int]($src.Height*$scale))))
    }finally{$src.Dispose()}
    $script:images+=$image;$tile.Image=$image
   }
   $desc=$row.($script:lang+'Description')
   $state=if($row.id -in @(153,248,373)){L '左键领取1条；每条需要1个装备空位' 'Left-click: one fish; requires one equipment slot'}elseif($row.id -in $eligible){L '左键 1 件，右键 10 件' 'Left: 1, right: 10'}elseif($row.type -eq 38){L '剧情道具，提前领取可能推进任务（仅预览）' 'Story item; early acquisition can advance quests (preview)'}else{L '仅预览' 'Preview'}
   $tip.SetToolTip($tile,"$name`n$desc`n$state")
  }
 }finally{$script:rebuilding=$false}
}
function Set-Language {
 $script:rebuilding=$true
 $old=$categories.SelectedNode.Tag
 $categories.Nodes.Clear()
 for($w=0;$w -lt 3;$w++){
  $namesZh=@('第一世界','第二世界','第三世界');$namesEn=@('World 1','World 2','World 3')
  $node=New-Object Windows.Forms.TreeNode((L $namesZh[$w] $namesEn[$w]))
  $node.Tag=[pscustomobject]@{world=(1 -shl $w);category=-1}
  $null=$categories.Nodes.Add($node)
  if($old -and $old.world -eq $node.Tag.world -and $old.category -eq -1){$categories.SelectedNode=$node}
  $options=@([pscustomobject]@{id=-2;zh='可领取';en='Available'},[pscustomobject]@{id=-3;zh='鱼类及水产';en='Fishing catches'})
  foreach($t in @($rows.type|Sort-Object -Unique)){
   $row=$rows|Where-Object type -eq $t|Select-Object -First 1
   $options += [pscustomobject]@{id=$t;zh=$row.zhType;en=$row.enType}
  }
  foreach($option in $options){
   $child=New-Object Windows.Forms.TreeNode($option.($script:lang))
   $child.Tag=[pscustomobject]@{world=(1 -shl $w);category=$option.id}
   $null=$node.Nodes.Add($child)
   if($old -and $old.world -eq $child.Tag.world -and $old.category -eq $child.Tag.category){$categories.SelectedNode=$child}
  }
  $node.Expand()
 }
 if(!$categories.SelectedNode){$categories.SelectedNode=$categories.Nodes[0]}
 $searchLabel.Text=L '搜索名称或编号' 'Name or ID'
 $speedLabel.Text=L '主角移速' 'Move speed'
 $form.Text=L 'Crashlands · 取物面板' 'Crashlands · Items'
 if($EnableToggle){$form.Text+="  [F8]"}
 $langButton.Text=L 'English' '中文'
 $refresh.Text=L '刷新进度' 'Refresh progress'
 $hint.Text=L '左键 1 件　右键 10 件' 'Left click: 1   Right click: 10'
 $script:rebuilding=$false;Render
}
$langButton.Add_Click({$script:lang=if($script:lang -eq 'zh'){'en'}else{'zh'};Set-Language})
$categories.Add_AfterSelect({if(!$script:rebuilding){$script:page=1;Render}})
$search.Add_TextChanged({$script:page=1;Render})
$prev.Add_Click({$script:page--;Render});$next.Add_Click({$script:page++;Render})
$pageBox.Add_ValueChanged({if(!$script:rebuilding){$script:page=[int]$pageBox.Value;Render}})
Set-Language
$timer=New-Object Windows.Forms.Timer
$timer.Interval=250
$timer.Add_Tick({
 if(!(Get-Process -Id $GameProcessId -ErrorAction SilentlyContinue)){[Windows.Forms.Application]::ExitThread();return}
 if($recipeStatus){$recipeStatus.Text=$status.Text}
 if(!$script:pending){return}
 $r=if(Test-Path $receipt){Get-Content $receipt -First 1}
 if($r -match "^$($script:pending) (\w+)$"){
  $code=$Matches[1];$completedToken=$script:pending;$script:pending=0
  $status.Text=switch($code){
   refreshed {
    $snapshot=Join-Path $runtime "panel-$GameProcessId.materials"
    $lines=@(Get-Content -LiteralPath $snapshot)
    $badLines=@($lines|Select-Object -Skip 1|Where-Object {$_ -notmatch '^(\d+) (4|10|11|26|32) (\d+) ([1-7]) ([01]) ([01])$'})
    if($lines.Count -gt 0 -and $lines[0] -eq "$completedToken" -and $badLines.Count -eq 0){
     $newEligible=@();$script:rows=@()
     foreach($line in ($lines|Select-Object -Skip 1)){
      $null=$line -match '^(\d+) (4|10|11|26|32) (\d+) ([1-7]) ([01]) ([01])$'
      $itemId=[int]$Matches[1];$itemType=[int]$Matches[2];$spriteId=[int]$Matches[3]
      if($Matches[5] -eq "1"){$newEligible+=$itemId}
      if($itemId -notin $rows.id){
       $script:rows+= [pscustomobject]@{
        id=$itemId;type=$itemType;sprite=$spriteId;stackLimit=-1;worlds=[int]$Matches[4];fish=($Matches[6] -eq "1")
        zh=$nativeText['zh-cn'].IN.text."$itemId";en=$nativeText['en'].IN.text."$itemId"
        zhDescription=$nativeText['zh-cn'].ID.text."$itemId";enDescription=$nativeText['en'].ID.text."$itemId"
        zhType=$nativeText['zh-cn'].ITN.text."$itemType";enType=$nativeText['en'].ITN.text."$itemType"
       }
      }
     }
     $taskPath=Join-Path $runtime 'active-task-items.tsv'
     if(Test-Path $taskPath){
      foreach($line in @(Get-Content -LiteralPath $taskPath -Encoding UTF8)){
       if($line -notmatch '^(\d+)	(.+)$'){throw 'Invalid task item snapshot'}
       $taskId=[int]$Matches[1];$taskName=$Matches[2]
       $script:rows += [pscustomobject]@{id=$taskId;type=38;sprite=1336;stackLimit=-1;worlds=7;fish=$false;zh=$taskName;en=$taskName;zhDescription='当前任务限定道具；领取可能满足任务持有条件';enDescription='Active quest item; claiming may satisfy quest ownership requirements';zhType='当前任务道具';enType='Current quest items'}
       $newEligible += $taskId
      }
     }
     $script:eligible=$newEligible
     $script:hasSnapshot=$true
     Set-Language
     L "已刷新，可领取 $($eligible.Count) 种物品" "Refreshed: $($eligible.Count) items"
    }else{
     $script:eligible=@();$script:hasSnapshot=$false;Render
     L '刷新结果无效，请重试' 'Invalid refresh result. Try again'
    }
   }
   progression_error {$script:eligible=@();$script:hasSnapshot=$false;Render;L '图鉴或掉落表读取失败，详细原因已写入日志' 'Could not read progression or drop tables. Details logged'}
   fish_single {L '任务鱼每次领取1条，请使用左键；每条需要1个装备空位' 'Quest fish: left-click to claim one. Each needs one equipment slot'}
   capacity {L '没有可用装备空位，未领取任务鱼' 'No free equipment slot; no quest fish granted'}
   recipe_ground {L '图纸已交由原生掉落流程生成，请关闭面板并拾取' 'Native recipe drop requested. Close the panel and pick it up'}
   recipe_existing {L '已选中场景中尚未拾取的图纸，请关闭面板让角色拾取，再申请下一张' 'Targeted the existing recipe pickup. Close the panel to collect it before requesting another'}
   recipe_animation {L '原生新图纸演出尚未结束，请关闭面板待演出完成后再试' 'Native recipe reveal is still active. Close the panel and let it finish'}
   recipe_none {L '原生筛选没有可掉落候选：未学不等于当前可掉落，请核对工作台、剧情及配方变体条件' 'No new recipe is currently available. Recipes may be learned or progression requirements unmet'}
   recipe_complete {L '当前世界普通来源的图纸已全部解锁' 'All ordinary-source recipes in this world are already unlocked'}
   recipe_wait {L '原生图纸掉落冷却中，请稍后再试' 'Native recipe drop is cooling down. Try again shortly'}
   recipe_disabled {L '当前游戏进度禁止图纸掉落' 'Recipe drops are disabled in the current game state'}
   ok {"+$script:lastCount  $script:lastItem"}
   stock {L '当前库存数量无法核验' 'Cannot verify current inventory count'}
   multiplayer {L '当前场景不支持单人取物' 'Single-player world required'}
   unconfirmed {$script:locked=$true;L '库存回读异常，领取已锁定，请核对工作台' 'Count mismatch. Check inventory; collection locked'}
   default {L '本次请求未执行' 'Request declined'}
  }
 }elseif(([DateTime]::UtcNow-$script:requestedAt).TotalSeconds -gt 12){
   $script:locked=$true;$script:pending=0
   $status.Text=L '结果无法确认，请核对库存；本次会话已锁定领取' 'Receipt unavailable. Check inventory; collection locked'
 }
})
$tabs=New-Object Windows.Forms.TabControl
$tabs.Dock='Fill'
$itemsPage=New-Object Windows.Forms.TabPage
$extraPage=New-Object Windows.Forms.TabPage
$recipePage=New-Object Windows.Forms.TabPage
$itemsPage.BackColor=$form.BackColor
$extraPage.BackColor=$form.BackColor
$recipePage.BackColor=$form.BackColor
$extraPage.ForeColor=$form.ForeColor
$recipePage.ForeColor=$form.ForeColor
foreach($control in @($form.Controls)){$itemsPage.Controls.Add($control)}
$null=$tabs.TabPages.Add($itemsPage)
$null=$tabs.TabPages.Add($extraPage)
$null=$tabs.TabPages.Add($recipePage)
$recipeButton=New-Object Windows.Forms.Button
$recipeButton.BackColor=[Drawing.ColorTranslator]::FromHtml('#40354F')
$recipeButton.ForeColor=$form.ForeColor
$recipeButton.SetBounds(20,25,330,40)
$recipeButton.Add_Click({Request-Item ([pscustomobject]@{id=-2;zh='随机图纸';en='Random recipe'}) 1})
$recipePage.Controls.Add($recipeButton)
$recipeHelp=New-Object Windows.Forms.Label
$recipeHelp.SetBounds(20,85,790,120)
$recipePage.Controls.Add($recipeHelp)
$recipeStatus=New-Object Windows.Forms.Label
$recipeStatus.SetBounds(20,220,790,100)
$recipePage.Controls.Add($recipeStatus)
$form.ClientSize=[Drawing.Size]::new(880,630)
$form.Controls.Add($tabs)
$mapIni=Join-Path $runtime 'CrashlandsMap.ini'
$expand=New-Object Windows.Forms.CheckBox
$expand.SetBounds(20,25,790,35)
$expand.Checked=(Test-Path $mapIni) -and [bool](Select-String -Path $mapIni -Pattern '^Expand=1$')
$extraPage.Controls.Add($expand)
$mapHelp=New-Object Windows.Forms.Label
$mapHelp.SetBounds(20,75,790,100)
$extraPage.Controls.Add($mapHelp)
$expand.Add_CheckedChanged({
 [IO.File]::WriteAllLines($mapIni,@('[Map]',("Expand="+[int]$expand.Checked)),[Text.Encoding]::ASCII)
})
function Set-ExtraLanguage {
 $itemsPage.Text=L '取物' 'Items'
 $extraPage.Text=L '额外功能' 'Extras'
 $recipePage.Text=L '图纸' 'Recipes'
 $recipeButton.Text=L '随机掉落一张可获得的图纸' 'Drop one available random recipe'
 $recipeHelp.Text=L '从当前世界普通怪物、采集和钓鱼来源掉落未学图纸，无需先打怪或采集。保留原生科技条件、任务及Boss专属奖励；面板领取无冷却。关闭面板后拾取。' 'Drops unlearned recipes from all ordinary combat, gathering and fishing sources in this world. Native technology gates and quest/Boss exclusives remain. No prior harvest or kill required. No panel cooldown. Close the panel to collect.'
 $expand.Text=L '移动时扩大地图揭示范围' 'Expand map exploration while moving'
 $mapHelp.Text=L '正常探索位置周围额外揭示一圈地图格。关闭后停止扩展，已揭示区域会保留并可能随游戏保存。' 'Reveal one additional ring of map cells around normal exploration. Turning this off stops expansion. Revealed areas remain and may be saved by the game.'
}
$langButton.Add_Click({Set-ExtraLanguage})
Set-ExtraLanguage
. (Join-Path $PSScriptRoot 'panel-window.ps1')
