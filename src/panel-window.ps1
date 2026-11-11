# Keep the keyboard lease on the same STA thread as the visible window.
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class PanelKeys {
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint pid);
 [DllImport("user32.dll")] public static extern short GetAsyncKeyState(int key);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
 [StructLayout(LayoutKind.Sequential)] public struct Rect { public int left,top,right,bottom; }
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd,out Rect rect);
 [DllImport("user32.dll",EntryPoint="SetWindowLongPtrW",SetLastError=true)]
 public static extern IntPtr SetOwner(IntPtr popup,int index,IntPtr owner);
}
'@
$lease=[Threading.Mutex]::new($false,"Local\CrashlandsPanelVisible-$GameProcessId")
$script:holding=$false
$script:returnWindow=[IntPtr]::Zero
$form.MinimizeBox=$false
$form.Add_VisibleChanged({
 if($form.Visible -and !$script:holding){
  try{$script:holding=$lease.WaitOne(100)}catch [Threading.AbandonedMutexException]{$script:holding=$true}
  if(!$script:holding){$form.Hide()}
 }elseif(!$form.Visible -and $script:holding){$lease.ReleaseMutex();$script:holding=$false}
})
function Switch-Panel {
 if($form.Visible){
  $focused=[PanelKeys]::GetForegroundWindow() -eq $form.Handle
  $form.Hide()
  if($focused -and $script:returnWindow -ne [IntPtr]::Zero){
   [uint32]$owner=0
   $null=[PanelKeys]::GetWindowThreadProcessId($script:returnWindow,[ref]$owner)
   if($owner -eq $GameProcessId){$null=[PanelKeys]::SetForegroundWindow($script:returnWindow)}
  }
 }else{
  $window=[PanelKeys]::GetForegroundWindow()
  [uint32]$owner=0
  $null=[PanelKeys]::GetWindowThreadProcessId($window,[ref]$owner)
  if($owner -eq $GameProcessId){
   $script:returnWindow=$window
   $rect=New-Object 'PanelKeys+Rect'
   if([PanelKeys]::GetWindowRect($window,[ref]$rect)){
    $area=[Windows.Forms.Screen]::FromHandle($window).WorkingArea
    $x=[int](($rect.left+$rect.right-$form.Width)/2)
    $y=[int](($rect.top+$rect.bottom-$form.Height)/2)
    $x=[Math]::Max($area.Left,[Math]::Min($x,$area.Right-$form.Width))
    $y=[Math]::Max($area.Top,[Math]::Min($y,$area.Bottom-$form.Height))
    $form.StartPosition='Manual'
    $form.Location=[Drawing.Point]::new($x,$y)
   }
   $null=[PanelKeys]::SetOwner($form.Handle,-8,$window)
  }
  $form.Show();$form.Activate()
 }
}
$tray=New-Object Windows.Forms.NotifyIcon
$tray.Icon=[Drawing.SystemIcons]::Application
$tray.Text=if($EnableToggle){'Crashlands · F8'}else{'Crashlands'}
$tray.Add_MouseClick({param($sender,$e) if($e.Button -eq 'Left'){Switch-Panel}})
$tray.Visible=$true
$form.Add_FormClosing({param($sender,$e)
 if($e.CloseReason -eq 'UserClosing'){$e.Cancel=$true;$form.Hide()}
})
$keyTimer=New-Object Windows.Forms.Timer
$keyTimer.Interval=40
$script:keyWasDown=$false
$keyTimer.Add_Tick({
 if(!$EnableToggle){return}
 $down=([PanelKeys]::GetAsyncKeyState(119) -band 32768) -ne 0
 $edge=$down -and !$script:keyWasDown
 $script:keyWasDown=$down
 if(!$edge){return}
 $window=[PanelKeys]::GetForegroundWindow();[uint32]$owner=0
 $null=[PanelKeys]::GetWindowThreadProcessId($window,[ref]$owner)
 if($owner -ne $GameProcessId -and $window -ne $form.Handle){return}
 foreach($key in 16,17,18,91,92){if([PanelKeys]::GetAsyncKeyState($key) -band 32768){return}}
 Switch-Panel
})
$timer.Start();$keyTimer.Start()
try{
 if(!$EnableToggle){$form.Show()}
 [Windows.Forms.Application]::Run()
}finally{
 $tray.Dispose();$keyTimer.Dispose();$timer.Dispose();$form.Dispose()
 if($script:holding){$lease.ReleaseMutex();$script:holding=$false}
 $lease.Dispose();foreach($img in $script:images){$img.Dispose()};$tip.Dispose()
}
