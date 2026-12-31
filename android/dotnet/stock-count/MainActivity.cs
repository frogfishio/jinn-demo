// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System.IO;
using Android.App;
using Android.Content.PM;
using Android.OS;

namespace StockCount;

/// <summary>
/// The application on Android: one activity that shows one view. It stays
/// through a turn of the phone and a change to dark, which only reach the view.
/// </summary>
[Activity(
    Label = "Stock count",
    Name = "io.frogfish.jinn.demo.stockcount.MainActivity",
    Theme = "@style/Stock",
    MainLauncher = true,
    Exported = true,
    LaunchMode = LaunchMode.SingleTask,
    ConfigurationChanges = ConfigChanges.Orientation | ConfigChanges.ScreenSize | ConfigChanges.ScreenLayout
        | ConfigChanges.SmallestScreenSize | ConfigChanges.Keyboard | ConfigChanges.KeyboardHidden
        | ConfigChanges.Navigation | ConfigChanges.UiMode | ConfigChanges.Density)]
sealed class MainActivity : Activity
{
    PageView? _view;

    protected override void OnCreate(Bundle? state)
    {
        base.OnCreate(state);
        _view = new PageView(this, Path.Combine(FilesDir!.AbsolutePath, "count.txt"));
        SetContentView(_view);
        _view.RequestFocus();
    }

    protected override void OnDestroy()
    {
        _view?.Close();
        base.OnDestroy();
    }
}
