#include <benchmark/benchmark.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <string>

// What a document costs: a scene's content (objects of floats, integers, a UID's halves, bools, strings, a nested object, an array) read from
// and written to JSON, serialized from its reflected classes and deserialized into them, and its values read one by one. Only what every
// version of Document has (SetValue, the Get getters, ReadText, WriteText, the Serializer): the same file measures another version

namespace hod
{
	class BenchColor
	{
		REFLECTED_CLASS_NO_VIRTUAL(BenchColor)

	public:
		float _r = 0.0f;
		float _g = 0.0f;
		float _b = 0.0f;
		float _a = 1.0f;
	};

	DESCRIBE_REFLECTED_CLASS(BenchColor)
	{
		HOD_PROPERTY(_r);
		HOD_PROPERTY(_g);
		HOD_PROPERTY(_b);
		HOD_PROPERTY(_a);
	}

	class BenchUid
	{
		REFLECTED_CLASS_NO_VIRTUAL(BenchUid)

	public:
		uint64_t _low = 0;
		uint64_t _high = 0;
	};

	DESCRIBE_REFLECTED_CLASS(BenchUid)
	{
		HOD_PROPERTY(_low);
		HOD_PROPERTY(_high);
	}

	class BenchComponent
	{
		REFLECTED_CLASS_NO_VIRTUAL(BenchComponent)

	public:
		uint64_t         _localId = 0;
		BenchUid         _resource; // Two random halves: half of them above an int64_t's range
		float            _x = 0.0f;
		float            _y = 0.0f;
		float            _rotation = 0.0f;
		float            _scale = 1.0f;
		int16_t          _order = 0;
		uint16_t         _layer = 0;
		bool             _enabled = true;
		String           _name;
		BenchColor       _color;
		Vector<uint32_t> _indices;
	};

	DESCRIBE_REFLECTED_CLASS(BenchComponent)
	{
		HOD_PROPERTY(_localId);
		HOD_PROPERTY(_resource);
		HOD_PROPERTY(_x);
		HOD_PROPERTY(_y);
		HOD_PROPERTY(_rotation);
		HOD_PROPERTY(_scale);
		HOD_PROPERTY(_order);
		HOD_PROPERTY(_layer);
		HOD_PROPERTY(_enabled);
		HOD_PROPERTY(_name);
		HOD_PROPERTY(_color);
		HOD_PROPERTY(_indices);
	}

	class BenchScene
	{
		REFLECTED_CLASS_NO_VIRTUAL(BenchScene)

	public:
		String                 _name;
		Vector<BenchComponent> _components;
	};

	DESCRIBE_REFLECTED_CLASS(BenchScene)
	{
		HOD_PROPERTY(_name);
		HOD_PROPERTY(_components);
	}

	namespace
	{
		constexpr uint32_t ComponentCount = 1000;
		constexpr uint32_t ValueCount = 4096;

		/// @brief SplitMix64: the same values on each run, whatever the version measured
		uint64_t Next(uint64_t& state)
		{
			state += 0x9E3779B97F4A7C15ull;
			uint64_t value = state;
			value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
			value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
			return value ^ (value >> 31);
		}

		/// @brief A float of [min, min + range[ with a fraction, not a round one: its shortest text has the digits of most
		float NextFloat(uint64_t& state, float min, float range)
		{
			return min + range * static_cast<float>(Next(state) % 1000003) / 1000003.0f;
		}

		BenchScene MakeScene()
		{
			BenchScene scene;
			scene._name = "Benchmark scene";
			uint64_t state = 1;
			for (uint32_t index = 0; index < ComponentCount; ++index)
			{
				BenchComponent& component = scene._components.EmplaceBack();
				component._localId = index + 1;
				component._resource._low = Next(state);
				component._resource._high = Next(state);
				component._x = NextFloat(state, -1000.0f, 2000.0f);
				component._y = NextFloat(state, -1000.0f, 2000.0f);
				component._rotation = NextFloat(state, 0.0f, 360.0f);
				component._scale = NextFloat(state, 0.5f, 1.5f);
				component._order = static_cast<int16_t>(static_cast<int64_t>(Next(state) % 201) - 100);
				component._layer = static_cast<uint16_t>(Next(state) % 8);
				component._enabled = (Next(state) % 2) == 0;
				component._name = ("Component " + std::to_string(index)).c_str();
				component._color._r = NextFloat(state, 0.0f, 1.0f);
				component._color._g = NextFloat(state, 0.0f, 1.0f);
				component._color._b = NextFloat(state, 0.0f, 1.0f);
				for (uint32_t indexIndex = 0; indexIndex < 8; ++indexIndex)
				{
					component._indices.PushBack(static_cast<uint32_t>(Next(state) % 100000));
				}
			}
			return scene;
		}

		/// @brief Made once, read by every benchmark (WriteText takes its document as not const)
		struct Data
		{
			BenchScene scene = MakeScene();
			Document   serialized; // By the Serializer: what the editor writes
			String     text;       // Its compact JSON
			Document   read;       // Read from it: what the runtime deserializes
			String     integersText;
			String     floatsText;

			Data()
			{
				Serializer::Serialize(scene, serialized.GetRootNode());
				DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
				writer.WriteText(serialized, text);
				DocumentReaderJson reader;
				reader.ReadText(read, text);

				uint64_t      state = 2;
				Document      integers;
				Document      floats;
				DocumentNode& integerValues = integers.GetRootNode().AddChild("values");
				DocumentNode& floatValues = floats.GetRootNode().AddChild("values");
				for (uint32_t index = 0; index < ValueCount; ++index)
				{
					integerValues.AddChild("").SetValue(static_cast<uint32_t>(Next(state) % 4000000000u));
					floatValues.AddChild("").SetValue(NextFloat(state, -1000.0f, 2000.0f));
				}
				writer.WriteText(integers, integersText);
				writer.WriteText(floats, floatsText);
			}
		};

		Data& GetData()
		{
			static Data data;
			return data;
		}
	}

	// The JSON text of the scene read into a document
	static void Document_ReadJson(benchmark::State& state)
	{
		Data& data = GetData();
		for (auto _ : state)
		{
			Document           document;
			DocumentReaderJson reader;
			benchmark::DoNotOptimize(reader.ReadText(document, data.text));
		}
		state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) * data.text.Size());
	}

	BENCHMARK(Document_ReadJson)->Unit(benchmark::kMicrosecond);

	// The document the Serializer made written as JSON
	static void Document_WriteJsonCompact(benchmark::State& state)
	{
		Data& data = GetData();
		for (auto _ : state)
		{
			String             text;
			DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
			benchmark::DoNotOptimize(writer.WriteText(data.serialized, text));
		}
		state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) * data.text.Size());
	}

	BENCHMARK(Document_WriteJsonCompact)->Unit(benchmark::kMicrosecond);

	static void Document_WriteJsonIndented(benchmark::State& state)
	{
		Data& data = GetData();
		for (auto _ : state)
		{
			String             text;
			DocumentWriterJson writer;
			benchmark::DoNotOptimize(writer.WriteText(data.serialized, text));
		}
	}

	BENCHMARK(Document_WriteJsonIndented)->Unit(benchmark::kMicrosecond);

	// The scene's instance written in a document
	static void Serializer_Serialize(benchmark::State& state)
	{
		Data& data = GetData();
		for (auto _ : state)
		{
			Document document;
			benchmark::DoNotOptimize(Serializer::Serialize(data.scene, document.GetRootNode()));
		}
	}

	BENCHMARK(Serializer_Serialize)->Unit(benchmark::kMicrosecond);

	// The document read from JSON deserialized into an instance: what loading an asset does once it is read
	static void Serializer_Deserialize(benchmark::State& state)
	{
		Data& data = GetData();
		for (auto _ : state)
		{
			BenchScene scene;
			benchmark::DoNotOptimize(Serializer::Deserialize(scene, data.read.GetRootNode()));
		}
	}

	BENCHMARK(Serializer_Deserialize)->Unit(benchmark::kMicrosecond);

	// The values of an array read from JSON, one by one as the type asked for
	static void Document_GetUInt32(benchmark::State& state)
	{
		Data&              data = GetData();
		Document           document;
		DocumentReaderJson reader;
		reader.ReadText(document, data.integersText);
		const DocumentNode* values = document.GetRootNode().GetChild("values");
		for (auto _ : state)
		{
			uint64_t sum = 0;
			for (const DocumentNode* value = values->GetFirstChild(); value != nullptr; value = value->GetNextSibling())
			{
				sum += value->GetUInt32();
			}
			benchmark::DoNotOptimize(sum);
		}
		state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * ValueCount);
	}

	BENCHMARK(Document_GetUInt32);

	static void Document_GetFloat32(benchmark::State& state)
	{
		Data&              data = GetData();
		Document           document;
		DocumentReaderJson reader;
		reader.ReadText(document, data.floatsText);
		const DocumentNode* values = document.GetRootNode().GetChild("values");
		for (auto _ : state)
		{
			float sum = 0.0f;
			for (const DocumentNode* value = values->GetFirstChild(); value != nullptr; value = value->GetNextSibling())
			{
				sum += value->GetFloat32();
			}
			benchmark::DoNotOptimize(sum);
		}
		state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * ValueCount);
	}

	BENCHMARK(Document_GetFloat32);

	// An array filled one value at a time
	static void Document_SetValue(benchmark::State& state)
	{
		for (auto _ : state)
		{
			Document      document;
			DocumentNode& values = document.GetRootNode().AddChild("values");
			for (uint32_t index = 0; index < ValueCount; ++index)
			{
				values.AddChild("").SetValue(index);
			}
			benchmark::DoNotOptimize(values.GetFirstChild());
		}
		state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * ValueCount);
	}

	BENCHMARK(Document_SetValue);
}
