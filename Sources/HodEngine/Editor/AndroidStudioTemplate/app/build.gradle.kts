plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "[[PRODUCT_IDENTIFIER]]"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        applicationId = "[[PRODUCT_IDENTIFIER]]"
        minSdk = 29
        targetSdk = 37
        versionCode = [[PRODUCT_VERSION_CODE]]
        versionName = "[[PRODUCT_VERSION]]"
        externalNativeBuild {
            cmake {
                arguments([[PROJECT_CMAKE_ARGS]])
            }
        }
        // What is compiled and what is packaged: the engine's own libraries (jniLibs) are there for each ABI it is installed for
        ndk {
            abiFilters += listOf([[PROJECT_ABIS]])
        }
    }

    sourceSets {
        getByName("main") {
            assets.directories += "[[PROJECT_GAME_DATAS]]"
            jniLibs.directories += "[[JNI_LIBS_DIR]]"
        }
    }

    packaging {
        jniLibs {
            excludes += listOf<String>([[EXCLUDED_JNI_LIBS]])
        }
    }

    buildTypes {
        release {
            // R8: the Java code and the resources never used are left out (see proguard-rules.pro)
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
    buildFeatures {
        prefab = true
    }
    externalNativeBuild {
        cmake {
            path = file("[[PROJECT_GAME_CMAKELIST]]")
            version = "4.4.5"
        }
    }
    ndkVersion = "30.0.16248370"
    buildToolsVersion = "37.0.0"
}

dependencies {
    implementation(libs.androidx.appcompat)
    implementation(files("[[EXTERNAL_JAR_DIR]]/games-activity.jar"))
}