# What R8 must keep as it is: what the native code finds by its name (FindClass, GetMethodID...), which R8 doesn't see.
# games-activity.jar comes without its rules: GameActivity's and GameTextInput's are these.
-keep class com.google.androidgamesdk.** { *; }
-keep class androidx.core.graphics.Insets { *; }
-keep class androidx.core.view.WindowInsetsCompat$Type { *; }

# The names and the lines of a Java callstack stay readable, without a mapping file to keep for each version: 70 KB
-dontobfuscate
-keepattributes SourceFile,LineNumberTable
