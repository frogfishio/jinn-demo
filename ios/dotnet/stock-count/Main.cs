// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.IO;
using Foundation;
using StockCount;
using UIKit;

UIApplication.Main(args, null, typeof(AppDelegate));

namespace StockCount
{
    /// <summary>Nothing to set up here: the window belongs to the scene.</summary>
    [Register("AppDelegate")]
    sealed class AppDelegate : UIApplicationDelegate;

    /// <summary>The application's one scene, which Info.plist names.</summary>
    [Register("SceneDelegate")]
    sealed class SceneDelegate : UIResponder, IUIWindowSceneDelegate
    {
        [Export("window")]
        public UIWindow? Window { get; set; }

        [Export("scene:willConnectToSession:options:")]
        public void WillConnect(UIScene scene, UISceneSession session, UISceneConnectionOptions options)
        {
            if (scene is UIWindowScene windowScene)
            {
                Window = new UIWindow(windowScene) { RootViewController = new PageController() };
                Window.MakeKeyAndVisible();
            }
        }
    }

    sealed class PageController : UIViewController
    {
        public override void LoadView()
        {
            var documents = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
            View = new PageView(Path.Combine(documents, "count.txt"));
        }

        public override UIInterfaceOrientationMask GetSupportedInterfaceOrientations() =>
            UIInterfaceOrientationMask.AllButUpsideDown;
    }
}
