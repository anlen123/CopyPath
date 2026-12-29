constexpr wchar_t panel[] = LR"(
<ScrollViewer xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
 xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" HorizontalContentAlignment="Stretch">
 <StackPanel Padding="26,16,26,24" Spacing="10" MaxWidth="780">
  <Grid Margin="0,0,0,8">
   <StackPanel Orientation="Horizontal" Spacing="14">
    <Border Background="{ThemeResource AccentFillColorDefaultBrush}" CornerRadius="10" Width="46" Height="46">
     <FontIcon Glyph="&#xE8C8;" Foreground="{ThemeResource TextOnAccentFillColorPrimaryBrush}" FontSize="24"/>
    </Border>
    <StackPanel>
     <TextBlock Text="路径粘贴" FontSize="24" FontWeight="SemiBold"/>
     <TextBlock x:Name="Status" Foreground="{ThemeResource TextFillColorSecondaryBrush}" FontSize="13"/>
    </StackPanel>
   </StackPanel>
   <ToggleSwitch x:Name="Listen" IsOn="True" OnContent="" OffContent="" MinWidth="0" HorizontalAlignment="Right" VerticalAlignment="Center" AutomationProperties.Name="监听剪贴板"/>
  </Grid>
  <Grid>
   <TextBlock Text="最近复制" FontWeight="SemiBold"/>
   <TextBlock x:Name="Count" HorizontalAlignment="Right" Opacity=".65"/>
  </Grid>
  <Border Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" BorderBrush="{ThemeResource CardStrokeColorDefaultBrush}" BorderThickness="1" CornerRadius="8" Padding="16,12">
   <ScrollViewer Height="68">
    <TextBlock x:Name="Preview" TextWrapping="Wrap" IsTextSelectionEnabled="True" FontFamily="Consolas" VerticalAlignment="Center"/>
   </ScrollViewer>
  </Border>
  <TextBlock Text="粘贴快捷键" FontWeight="SemiBold" Margin="0,6,0,0"/>
  <StackPanel Orientation="Horizontal" Spacing="10">
   <ComboBox x:Name="Modifiers" Width="180"/>
   <TextBlock Text="+" VerticalAlignment="Center"/>
   <ComboBox x:Name="Key" Width="80"/>
   <Button x:Name="Apply" Content="保存快捷键" Style="{StaticResource AccentButtonStyle}"/>
  </StackPanel>
  <TextBlock Text="路径格式" FontWeight="SemiBold" Margin="0,8,0,0"/>
  <Border Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" CornerRadius="8" Padding="16,10">
   <StackPanel Spacing="5">
    <Grid><TextBlock Text="多文件分隔符" VerticalAlignment="Center"/><ComboBox x:Name="Separator" HorizontalAlignment="Right" Width="195"/></Grid>
    <Grid><TextBlock Text="给每条路径添加双引号" VerticalAlignment="Center"/><ToggleSwitch x:Name="Quote" HorizontalAlignment="Right" OnContent="" OffContent="" MinWidth="0"/></Grid>
    <Grid><TextBlock Text="使用正斜杠  /" VerticalAlignment="Center"/><ToggleSwitch x:Name="Slash" HorizontalAlignment="Right" OnContent="" OffContent="" MinWidth="0"/></Grid>
   </StackPanel>
  </Border>
  <TextBlock Text="常规" FontWeight="SemiBold" Margin="0,8,0,0"/>
  <Border Background="{ThemeResource CardBackgroundFillColorDefaultBrush}" CornerRadius="8" Padding="16,8">
   <StackPanel Spacing="4">
    <Grid>
     <TextBlock Text="将剪贴板图片保存为 PNG" VerticalAlignment="Center"/>
     <StackPanel Orientation="Horizontal" HorizontalAlignment="Right" Spacing="12">
      <Button x:Name="Folder" Content="打开目录"/>
      <ToggleSwitch x:Name="Images" OnContent="" OffContent="" MinWidth="0"/>
     </StackPanel>
    </Grid>
    <Grid><TextBlock Text="登录时在后台启动" VerticalAlignment="Center"/><ToggleSwitch x:Name="Startup" HorizontalAlignment="Right" OnContent="" OffContent="" MinWidth="0"/></Grid>
   </StackPanel>
  </Border>
  <TextBlock Text="关闭窗口后仍在托盘运行。右键托盘图标可暂停或退出。" FontSize="12" Opacity=".7"/>
 </StackPanel>
</ScrollViewer>)";
